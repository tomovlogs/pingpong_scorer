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

## Setup
1. Wire as in `wiring.png` (LEFT=GPIO34, RIGHT=GPIO35, NET=GPIO32; resistor + zener in parallel with each piezo).
2. Flash `pingpong_scorer.ino` with the Arduino IDE (ESP32 board package).
3. Open the app in Chrome (HTTPS page), tap Connect, pick "PingPongScorer".
4. Tune sensitivity with the app buttons (use "Sensor levels" to see readings).

Untested on hardware: expect to tune thresholds.
