# Ping-Pong Scorer

DIY automatic table-tennis scoring: an ESP32 reads three piezo vibration sensors
(left half, right half, net) and sends events over BLE to a web app.

- `pingpong_scorer.ino` – ESP32 firmware (hit detection, scoring rules, BLE UART)
- `index.html` / `scorer.html` – phone web app (Web Bluetooth; Chrome on Android/desktop)
- `wiring.svg` / `wiring.png` – wiring diagram

## Shopping list (~$20-30 total)

| # | Part | Qty | Rough price | Search term / notes |
|---|------|-----|-------------|---------------------|
| 1 | ESP32 DevKit | 1 | $8-12 | "ESP32-DevKitC" or "ESP32 WROOM-32 dev board". Any ESP32 with BLE works. |
| 2 | 27mm piezo disc with wires | 4 (3 needed + 1 spare) | ~$1 each, or ~$5-6 per 2-pack | "27mm piezo disc element with wires" |
| 3 | 1 MΩ resistor, 1/4 W | 5 (3 needed) | pennies | "1M ohm resistor 1/4W assortment" |
| 4 | 3.3 V zener diode (1N5226B or BZX55C3V3) | 5 (3 needed) | pennies | "3.3V zener diode 500mW" |
| 5 | Breadboard + jumper wires | 1 set | ~$5 | "breadboard jumper wire kit" |
| 6 | Double-sided foam mounting tape | 1 | ~$3 | Mounts sensors under the table and on the net post |
| 7 | USB cable (match your board's connector) | 1 | usually owned | Plus a phone charger or power bank for power |

Where to buy: Amazon, SparkFun, Adafruit or Mouser all carry everything, so you can
order in one cart. Prices are rough estimates and vary by shop.

**Don't skip the resistor and zener.** A piezo can spike above what the ESP32's 3.3 V
ADC pin tolerates; the 1 MΩ resistor and 3.3 V zener across each piezo protect the pin.

## Wiring and testing guide

![Wiring diagram](wiring.png)

Each sensor is the same circuit: piezo (+) to the ESP32 pin, piezo (-) to GND, with a
1 MΩ resistor and a 3.3 V zener diode in parallel across the piezo. The zener's bar
(cathode) goes on the signal side. All three grounds share one GND pin.

| Sensor | ESP32 pin | Where it goes |
|---|---|---|
| LEFT | GPIO 34 | under the left half of the table |
| RIGHT | GPIO 35 | under the right half |
| NET | GPIO 32 | on the net post |

### Before you start
- Install the Arduino IDE and the ESP32 board package (Boards Manager -> "esp32").
- Select board "ESP32 Dev Module" and the correct port.

### Step 1: Test the board alone (no sensors)
1. Upload `pingpong_scorer.ino`. If upload fails, hold the BOOT button while it says "Connecting...".
2. Open the Serial Monitor at 115200 baud. You should see `--- new match ---` and a score line.
3. Open the web app in Chrome (Android), tap Connect, pick "PingPongScorer". Score shows 0-0.

Don't continue until this works.

### Step 2: Wire one sensor
1. Build the LEFT circuit on a breadboard (GPIO 34).
2. Send `t` (app button "Sensor levels" or Serial Monitor). Readings should be near 0 when quiet.
3. Tap the piezo gently; you should see "bounce: LEFT". If not, check zener orientation and connections.

### Step 3: Add the other sensors
Repeat for RIGHT (GPIO 35) and NET (GPIO 32), sharing one GND. Tap each to confirm.

### Step 4: Mount and tune
1. Tape one sensor under the center of each half of the table, and one on the net post (foam tape works well). Keep sensors off the legs.
2. With the table quiet, send `t` several times to see idle noise.
3. Bounce a ball on each half; each should log a "bounce: LEFT/RIGHT".
4. Use the sensitivity buttons (`+` / `-`) until bounces register but footsteps and bumps don't. Default threshold is 400.

### Step 5: Play a test rally
Check that scoring matches what happened and read the reason logged for each point.

### Troubleshooting

| Problem | Likely cause |
|---|---|
| Nothing registers | Wiring or zener orientation; threshold too high |
| Triggers constantly | Threshold too low; sensors picking up footsteps through the legs |
| Both sides trigger per bounce | Normal cross-talk (the stronger one wins); center sensors, equal distance from edges |
| Wrong side detected | Swap the LEFT/RIGHT sensors or wires |
| Wrong points awarded | Check the log; scoring rules are simplified (no doubles, lets or out-of-bounds) |

## Hosting the app
The web app needs HTTPS for Web Bluetooth. Enable GitHub Pages (Settings -> Pages ->
deploy from `main`, `/ (root)`) and open the Pages link in Chrome on Android. iPhone
Safari does not support Web Bluetooth.

Untested on hardware: expect to tune thresholds.
