/*
  Ping-pong auto scorer  (ESP32 + 3 piezo sensors)

  Wiring (each piezo: + to pin, - to GND, 1 Mohm resistor AND 3.3 V zener
  in parallel across the piezo):
    LEFT  table sensor  -> GPIO 34
    RIGHT table sensor  -> GPIO 35
    NET   sensor        -> GPIO 32

  Output: Serial (115200) and BLE UART (device name "PingPongScorer").
  Use the web app (scorer.html) in Chrome on Android, or any BLE UART
  terminal app (e.g. nRF Connect / Serial Bluetooth Terminal for BLE).

  Commands (send one character):
    r  reset match          s  swap who serves first (resets match)
    +  threshold up         -  threshold down
    t  print live sensor levels (for tuning)   p  print score

  Simplified rules (see README notes at bottom):
    - Serve: ball must bounce on server's side, then receiver's side.
    - Rally: bounces must alternate sides. Two bounces in a row on the
      same side = the player on that side loses the point.
    - No bounce for RALLY_TIMEOUT_MS after a bounce = the player on the
      side of the last bounce failed to return it, so they lose the point.
    - Net hits are reported but do not change the score.
    - First to 11 with a 2-point lead. Serve changes every 2 points
      (every point from 10-10).
*/

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>

// Nordic UART Service (BLE serial) - what the web app connects to
#define SVC_UUID "6E400001-B5A3-F393-E0A9-E50E24DCCA9E"
#define RX_UUID  "6E400002-B5A3-F393-E0A9-E50E24DCCA9E"  // phone -> ESP32
#define TX_UUID  "6E400003-B5A3-F393-E0A9-E50E24DCCA9E"  // ESP32 -> phone

BLECharacteristic* txChar = nullptr;
volatile bool bleConnected = false;
volatile char cmdBuf[16];
volatile uint8_t cmdHead = 0, cmdTail = 0;

class ServerCb : public BLEServerCallbacks {
  void onConnect(BLEServer*) { bleConnected = true; }
  void onDisconnect(BLEServer*) { bleConnected = false; BLEDevice::startAdvertising(); }
};
class RxCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic* c) {
    auto v = c->getValue();
    for (size_t i = 0; i < v.length(); i++) {
      uint8_t n = (cmdHead + 1) % sizeof(cmdBuf);
      if (n != cmdTail) { cmdBuf[cmdHead] = v[i]; cmdHead = n; }
    }
  }
};

// ---- pins ----
const int PIN_L   = 34;
const int PIN_R   = 35;
const int PIN_NET = 32;

// ---- tuning ----
int   threshold          = 400;   // 0-4095 ADC counts; raise if false triggers
int   netThreshold       = 400;
const uint32_t CAPTURE_US   = 4000;   // window to find which table side hit harder
const uint32_t DEBOUNCE_MS  = 80;     // ignore new hits after one is registered
const uint32_t RALLY_TIMEOUT_MS = 2500;
const int      WIN_POINTS   = 11;

// ---- game state ----
enum Side { LEFT = 0, RIGHT = 1, NONE = 2 };
enum Phase { WAIT_SERVE, SERVED_BOUNCE1, RALLY };

Phase    phase = WAIT_SERVE;
Side     server = LEFT;
Side     lastBounce = NONE;
int      score[2] = {0, 0};
uint32_t lastHitMs = 0;
bool     gameOver = false;

const char* sideName(Side s) { return s == LEFT ? "LEFT" : "RIGHT"; }
Side other(Side s) { return s == LEFT ? RIGHT : LEFT; }

void say(const String& s) {
  Serial.println(s);
  if (bleConnected && txChar) {
    String line = s + "\n";
    for (size_t i = 0; i < line.length(); i += 20) {        // default MTU = 20 bytes
      String part = line.substring(i, i + 20);
      txChar->setValue((uint8_t*)part.c_str(), part.length());
      txChar->notify();
      delay(4);
    }
  }
}

void printScore() {
  say("S," + String(score[0]) + "," + String(score[1]) + "," + String(server == LEFT ? "L" : "R"));
  say("SCORE  LEFT " + String(score[0]) + " - " + String(score[1]) +
      " RIGHT   | serve: " + sideName(server));
}

Side startServer = LEFT;

void recomputeServer() {
  int total = score[0] + score[1];
  int swaps;
  if (score[0] >= WIN_POINTS - 1 && score[1] >= WIN_POINTS - 1) {
    // deuce: 10-10 reached at total 20, then alternate every point
    swaps = 10 + (total - 20);          // 10 swaps happened in first 20 points
  } else {
    swaps = total / 2;
  }
  server = (swaps % 2 == 0) ? startServer : other(startServer);
}

void resetRally() {
  phase = WAIT_SERVE;
  lastBounce = NONE;
}

void awardPoint(Side winner, const String& reason) {
  score[winner]++;
  say("POINT -> " + String(sideName(winner)) + " (" + reason + ")");
  recomputeServer();
  printScore();
  int a = score[winner], b = score[other(winner)];
  if (a >= WIN_POINTS && a - b >= 2) {
    say("GAME OVER - " + String(sideName(winner)) + " wins! Send 'r' to reset.");
    gameOver = true;
  }
  resetRally();
}

void resetMatch() {
  score[0] = score[1] = 0;
  gameOver = false;
  recomputeServer();
  resetRally();
  say("--- new match ---");
  printScore();
}

// Called for every confirmed table bounce.
void onBounce(Side s) {
  if (gameOver) return;
  say(String("bounce: ") + sideName(s));
  lastHitMs = millis();

  switch (phase) {
    case WAIT_SERVE:
      if (s == server) { phase = SERVED_BOUNCE1; lastBounce = s; }
      else awardPoint(s, "serve first hit wrong side");   // server's opponent side hit first -> server faulted
      break;

    case SERVED_BOUNCE1:
      if (s == other(server)) { phase = RALLY; lastBounce = s; }
      else awardPoint(other(server), "serve bounced twice on server side");
      break;

    case RALLY:
      if (s != lastBounce) lastBounce = s;                 // valid alternate bounce
      else awardPoint(other(s), "double bounce on " + String(sideName(s)));
      break;
  }
}

// ---- sensing ----
uint32_t lastTriggerMs = 0;

void checkSensors() {
  int l = analogRead(PIN_L);
  int r = analogRead(PIN_R);
  int n = analogRead(PIN_NET);

  bool tableTrig = (l > threshold || r > threshold);
  bool netTrig   = (n > netThreshold);
  if (!tableTrig && !netTrig) return;
  if (millis() - lastTriggerMs < DEBOUNCE_MS) return;
  lastTriggerMs = millis();

  // Capture window: track the peak on each channel.
  int pl = l, pr = r, pn = n;
  uint32_t t0 = micros();
  while (micros() - t0 < CAPTURE_US) {
    pl = max(pl, analogRead(PIN_L));
    pr = max(pr, analogRead(PIN_R));
    pn = max(pn, analogRead(PIN_NET));
  }

  // A net hit is the net sensor clearly stronger than both table sensors.
  if (pn > netThreshold && pn > pl && pn > pr) {
    say("net touch");
    return;
  }
  if (pl > threshold || pr > threshold) {
    // The sensor under the half that was struck sees the larger peak.
    onBounce(pl >= pr ? LEFT : RIGHT);
  }
}

void checkTimeout() {
  if (gameOver || phase == WAIT_SERVE) return;
  if (millis() - lastHitMs > RALLY_TIMEOUT_MS) {
    // Ball died on lastBounce side: that player failed to return it.
    if (phase == SERVED_BOUNCE1) {
      awardPoint(other(server), "serve never reached receiver");
    } else {
      awardPoint(other(lastBounce), "no return");
    }
  }
}

void handleCommand(char c) {
  switch (c) {
    case 'r': resetMatch(); break;
    case 's': startServer = other(startServer); resetMatch(); break;
    case '+': threshold += 50; netThreshold += 50; say("threshold " + String(threshold)); break;
    case '-': threshold = max(50, threshold - 50); netThreshold = max(50, netThreshold - 50);
              say("threshold " + String(threshold)); break;
    case 'p': printScore(); break;
    case 't': say("levels L=" + String(analogRead(PIN_L)) + " R=" + String(analogRead(PIN_R)) +
                  " NET=" + String(analogRead(PIN_NET))); break;
  }
}

void setup() {
  Serial.begin(115200);
  BLEDevice::init("PingPongScorer");
  BLEServer* srv = BLEDevice::createServer();
  srv->setCallbacks(new ServerCb());
  BLEService* svc = srv->createService(SVC_UUID);
  txChar = svc->createCharacteristic(TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
  txChar->addDescriptor(new BLE2902());
  BLECharacteristic* rx = svc->createCharacteristic(RX_UUID, BLECharacteristic::PROPERTY_WRITE |
                                                              BLECharacteristic::PROPERTY_WRITE_NR);
  rx->setCallbacks(new RxCb());
  svc->start();
  BLEAdvertising* adv = BLEDevice::getAdvertising();
  adv->addServiceUUID(SVC_UUID);
  adv->setScanResponse(true);
  BLEDevice::startAdvertising();
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);
  pinMode(PIN_L, INPUT); pinMode(PIN_R, INPUT); pinMode(PIN_NET, INPUT);
  resetMatch();
  say("Ready. Tap table to test; send 't' for levels, '+'/'-' to tune.");
}

void loop() {
  checkSensors();
  checkTimeout();
  while (Serial.available()) handleCommand(Serial.read());
  while (cmdTail != cmdHead) { char c = cmdBuf[cmdTail]; cmdTail = (cmdTail + 1) % sizeof(cmdBuf); handleCommand(c); }
}

/*
  Notes / limits
  - Untested on hardware: expect to tune `threshold` first. Use 't' to see
    idle noise, tap the table, set threshold above noise, below a real bounce.
  - Cross-talk: both table sensors feel every bounce; the stronger one wins.
    Mount them centered under each half, same distance from the table edge.
  - Doubles rules, lets and out-of-bounds shots are not modelled.
  - BLE works on ESP32, S3 and C3. Machine-readable score line: "S,left,right,server".
*/
