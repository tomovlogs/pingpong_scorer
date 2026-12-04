# Ping-Pong Scorer

DIY automatic table-tennis scoring: an ESP32 reads three piezo vibration sensors
(left half, right half, net) and sends events over BLE to a web app.

- `pingpong_scorer.ino` – ESP32 firmware (hit detection, scoring rules, BLE UART)
- `index.html` / `scorer.html` – phone web app (Web Bluetooth; Chrome on Android/desktop)
- `wiring.svg` / `wiring.png` – wiring diagram

## Parts (~$20-30)
ESP32 DevKit, 3x 27mm piezo discs, 3x 1 MΩ resistors, 3x 3.3 V zener diodes,
breadboard + jumpers, double-sided foam tape.

## Setup
1. Wire as in `wiring.png` (LEFT=GPIO34, RIGHT=GPIO35, NET=GPIO32; resistor + zener in parallel with each piezo).
2. Flash `pingpong_scorer.ino` with the Arduino IDE (ESP32 board package).
3. Open the app in Chrome (HTTPS page), tap Connect, pick "PingPongScorer".
4. Tune sensitivity with the app buttons (use "Sensor levels" to see readings).

Untested on hardware: expect to tune thresholds.
