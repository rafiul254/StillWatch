<p align="center">
  <img src="assets/banner.svg" alt="StillWatch: standing-water monitoring and dengue risk alerts" width="100%">
</p>

<h3 align="center">A low-cost IoT node that watches standing water and warns people before the mosquitoes fly.</h3>

<p align="center">
  <img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-2A7F7F?style=for-the-badge">
  <img alt="ESP32" src="https://img.shields.io/badge/ESP32-Arduino-E7352C?style=for-the-badge&logo=espressif&logoColor=white">
  <img alt="PlatformIO" src="https://img.shields.io/badge/PlatformIO-firmware-F5822A?style=for-the-badge&logo=platformio&logoColor=white">
  <img alt="Flask" src="https://img.shields.io/badge/Flask-server-000000?style=for-the-badge&logo=flask&logoColor=white">
  <img alt="Status: working prototype" src="https://img.shields.io/badge/version-2.0-2FA06B?style=for-the-badge">
  <img alt="UN SDGs 3, 11 and 13" src="https://img.shields.io/badge/SDG-3%20%7C%2011%20%7C%2013-12292F?style=for-the-badge">
</p>

<p align="center">
  <a href="#overview">Overview</a> &middot;
  <a href="#how-it-works">How it works</a> &middot;
  <a href="#risk-model">Risk model</a> &middot;
  <a href="#hardware">Hardware</a> &middot;
  <a href="#quick-start">Quick start</a> &middot;
  <a href="#demo-the-three-states">Demo</a> &middot;
  <a href="#api">API</a> &middot;
  <a href="#roadmap">Roadmap</a>
</p>

---

## Overview

Dengue is spread by *Aedes* mosquitoes, which breed in small pools of standing water: a flower tray, a rooftop pot, a blocked drain. From egg to flying mosquito takes roughly 7 to 10 days. Bangladesh had a record dengue season in 2023, with more than 300,000 reported cases and over 1,700 deaths, and 2026 had 195,360 cases and 565 deaths by 26 December (DGHS). Today, control usually starts after people fall ill, and nobody is watching the water itself.

**StillWatch** closes that gap. A small sensor node sits above a water source, measures the water level, counts **how long the water has stood unchanged**, combines that with temperature, humidity and rain into a **0 to 100 risk score**, and shows green, yellow or red locally and on a live map dashboard. Version 2 adds an acoustic check for female *Aedes* mosquitoes, Bangla Telegram alerts and cleanup verification.

| | |
|---|---|
| **What** | Standing-water monitoring node plus a live risk-map dashboard |
| **Why** | Find breeding sites days before mosquitoes emerge, not after cases appear |
| **Hardware** | ESP32, HC-SR04 ultrasonic sensor, DHT22, water probe, INMP441 mic, SW-420, GPS, TFT, LEDs, buzzer |
| **Software** | C++ firmware (PlatformIO) and a Python Flask server with a Leaflet map dashboard |
| **Cost** | Estimated BDT 2,500-3,000 per node |
| **Status** | v2: server tested by automated tests; v2 firmware awaiting hardware testing; acoustic model not yet trained |

## What is new in version 2

| Area | Version 1 | Version 2 |
|---|---|---|
| Evidence | Standing water and climate | Adds rain and a female-*Aedes* wingbeat classifier (model pending) |
| Network loss | Readings lost | Offline queue with signed hash chain (HMAC) |
| Server | In memory, one shared key | SQLite, one key per node |
| Alerts | Local only | Local plus Bangla Telegram |
| Follow-up | None | SW-420 based cleanup verification |
| Location | Fixed | NEO-6M GPS |

## Key features

- **Standing-time tracking.** The timer restarts if the water level changes by more than 1 cm, so only truly still water raises the score.
- **On-device scoring.** The ESP32 computes the risk score itself, so the display, LEDs and buzzer keep warning even without internet.
- **Local alerts.** A TFT screen shows the score, depth, temperature, humidity and standing time. Green, yellow and red LEDs plus a buzzer signal the risk level.
- **Live dashboard.** A map with colour-coded pins, a water-column risk gauge and a trend chart for each node.
- **Demo mode.** Press the BOOT button and one real second counts as one simulated hour, so the full green to red story can be shown in under a minute.
- **Safe ingestion.** API-key authentication, strict input validation and a request size limit on the server.

## How it works

```text
level, probe, DHT22, rain, mic, SW-420, GPS
  -> ESP32 (risk score + classifier) -> TFT, LEDs, buzzer
  -> signed HTTP (offline queue) -> Flask + SQLite -> map + Telegram
```

## Risk model

`R = 0.45 S + 0.25 T + 0.15 H + 0.15 Rain` (0 to 100; `R = 0` without water).

| Signal | Scoring |
|---|---|
| **S** standing time | hours unchanged &divide; 120, capped at 100% |
| **T** temperature | 100 at 25-30 &deg;C, 60 at 20-35 &deg;C otherwise, else 20 |
| **H** humidity | 100 above 70%, 70 at 60-70%, else 30 |
| **Rain** | current precipitation in mm &divide; 10, capped at 100% |

Low below 35 (green), Medium 35 to 65 (yellow), High from 65 (red and buzzer). **Confirmed** means High plus a female-*Aedes* detection with confidence of at least 0.8.

> The weights are an initial heuristic, not clinically validated. `ml/calibrate.py` can refit them once real field data exists.

## Prototype

<table align="center">
  <tr>
    <td align="center" valign="top" width="38%">
      <img src="docs/images/prototype.jpg" alt="StillWatch prototype on a breadboard next to a water tray" width="100%"><br>
      <sub><b>Working prototype</b> with the water tray, ultrasonic sensor and TFT display</sub>
    </td>
    <td align="center" valign="top" width="62%">
      <img src="docs/images/dashboard.jpg" alt="StillWatch dashboard showing a map, a risk gauge and node readings" width="100%"><br>
      <sub><b>Live dashboard</b> showing the risk gauge, depth, temperature and humidity for node-01</sub>
    </td>
  </tr>
</table>

## Hardware

Full parts list, pin map and wiring diagram: [docs/HARDWARE.md](docs/HARDWARE.md).

Changes from version 1: TFT RESET moved to GPIO25, probe power moved to GPIO22, and the INMP441, SW-420 and GPS were added. The HC-SR04 ECHO pin must go through the 4.7k/10k divider.

## Quick start

### 1. Get the code

```bash
git clone https://github.com/rafiul254/StillWatch.git
cd StillWatch
```

### 2. Start the server

```bash
cd server
python -m venv .venv
# Windows:      .venv\Scripts\activate
# macOS/Linux:  source .venv/bin/activate
pip install -r requirements.txt

# Windows PowerShell
$env:STILLWATCH_NODE_KEYS="sw-01:long-random-key"
$env:STILLWATCH_ADMIN_KEY="another-key"
$env:TELEGRAM_BOT_TOKEN="token-from-BotFather"
$env:TELEGRAM_CHAT_ID="your-chat-id"
# macOS/Linux: use export NAME="value"

python app.py
```

Open <http://localhost:5000>. Find your computer's IP address (`ipconfig` or `ifconfig`) and allow port 5000 through the firewall so the ESP32 can reach it.

### 3. Flash the node

1. Open the `firmware/` folder in VS Code with the PlatformIO extension.
2. Copy `include/config.example.h` to `include/config.h` and set your WiFi name and password, `SERVER_URL` (your computer's IP), the same node key as `API_KEY`, `SENSOR_HEIGHT_CM`.
3. Select the environment that matches your display: `st7735` or `ili9341`.
4. Upload, then open the serial monitor at 115200 baud.

The ESP32 and the computer must be on the same network. A phone hotspot works well.

### 4. Calibrate (about 2 minutes)

- **Water level.** With the tray empty, read `dist=` in the serial monitor and set `SENSOR_HEIGHT_CM` to that value. An empty tray should then report a depth of about 0.
- **Probe.** Dry tips should read close to 0 and wet tips well above 600. Adjust `PROBE_WET_THRESHOLD` in `include/config.h` if needed. The acoustic model is optional: see [docs/DATASETS.md](docs/DATASETS.md).

## Demo: the three states

| State | What to do | Expected result |
|---|---|---|
| **Low (green)** | Empty tray, dry probe tips | `risk=0`, green LED, display shows "Water: NO" |
| **Medium (yellow)** | Add water and put both probe tips in it | `risk` about 36, yellow LED, "Water: YES" |
| **High (red)** | Keep the water still and press the **BOOT** button | footer shows DEMO, the score rises, then passes 65 and the red LED and buzzer start |

Example serial output (live mode):

```text
dist=17.0 probe=4095 T=25.5 H=69 still=0.0h risk=36 tier=NORMAL
```

In demo mode, one second counts as one simulated hour. Moving the water by more than 1 cm restarts the standing timer.

## Tests

The server has automated tests for authentication, input validation, node status and history.

```bash
cd server
pip install -r requirements-dev.txt
pytest
```

## API

| Method | Endpoint | Description |
|---|---|---|
| `POST` | `/api/data` | Signed reading: `X-Node-ID`, `X-API-Key`, `X-Prev-Hash`, `X-Hash` |
| `GET` | `/api/nodes` | Latest reading per node, highest priority first |
| `GET` | `/api/history/<node_id>` | Risk history |
| `POST` | `/api/intervention/<node_id>` | Log a cleanup (admin key) |

Try it without hardware: `python server/simulate.py sw-01 long-random-key`

## Project structure

```text
firmware/   ESP32 code (main, audio, net, display)
server/     Flask API, dashboard, simulator, tests
ml/         dataset preparation and weight calibration
docs/       hardware, calibration, datasets, tests, images
assets/     graphics
```

## Security

- Per-node keys; every reading is signed with HMAC-SHA256.
- Input validation and a request size limit.
- Keys and Telegram token stay out of version control.
- Plain HTTP on a local network: use a private hotspot; add HTTPS before real use.

## Known limitations

- The acoustic model is not trained yet, so no node reports Confirmed.
- The microphone works only at close range.
- The HC-SR04 is not waterproof.
- Power is USB only, and the risk weights are uncalibrated.

## Roadmap

- [x] Sensing, risk score, TFT and local alerts
- [x] SQLite, per-node keys, signed records, Telegram alert code
- [ ] Hardware testing of version 2
- [ ] Train and test the acoustic model
- [ ] Waterproof sensor, solar power and LoRa
- [ ] HTTPS and a field pilot

## Sustainable Development Goals

| Goal | Contribution |
|---|---|
| **SDG 3** Good Health and Well-being | Early warning to help reduce dengue infections |
| **SDG 11** Sustainable Cities and Communities | Ward-level risk maps so clean-up can target the highest-risk sites |
| **SDG 13** Climate Action | Adapts public-health response to warmer, wetter conditions |

## Author

**Md. Rafiul Islam**, B.Sc. student in IoT & Robotics Engineering, University of Frontier Technology, Bangladesh.

[![GitHub](https://img.shields.io/badge/GitHub-rafiul254-181717?style=flat-square&logo=github)](https://github.com/rafiul254)

## License

Released under the [MIT License](LICENSE).

## Acknowledgements

[Flask](https://flask.palletsprojects.com/), [Leaflet](https://leafletjs.com/) and [OpenStreetMap](https://www.openstreetmap.org/copyright) contributors, [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI), [Adafruit DHT sensor library](https://github.com/adafruit/DHT-sensor-library), [ArduinoJson](https://arduinojson.org/). Dengue statistics are from the Directorate General of Health Services (DGHS), Bangladesh.

<p align="center">
  <img src="assets/footer.svg" alt="StillWatch. Built for a safer Bangladesh. SDG 3, 11 and 13." width="100%">
</p>
