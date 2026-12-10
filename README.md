<p align="center">
  <img src="assets/banner.svg" alt="StillWatch: standing-water monitoring and dengue risk alerts" width="100%">
</p>

<h3 align="center">A low-cost IoT node that watches standing water and warns people before the mosquitoes fly.</h3>

<p align="center">
  <img alt="License: MIT" src="https://img.shields.io/badge/license-MIT-2A7F7F?style=for-the-badge">
  <img alt="ESP32" src="https://img.shields.io/badge/ESP32-Arduino-E7352C?style=for-the-badge&logo=espressif&logoColor=white">
  <img alt="PlatformIO" src="https://img.shields.io/badge/PlatformIO-firmware-F5822A?style=for-the-badge&logo=platformio&logoColor=white">
  <img alt="Flask" src="https://img.shields.io/badge/Flask-server-000000?style=for-the-badge&logo=flask&logoColor=white">
  <img alt="Status: working prototype" src="https://img.shields.io/badge/status-working%20prototype-2FA06B?style=for-the-badge">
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

Dengue is spread by *Aedes* mosquitoes, which breed in small pools of standing water: a flower tray, a rooftop pot, a blocked drain. From egg to flying mosquito takes roughly 7 to 10 days. Bangladesh had a record dengue season in 2023, with more than 300,000 reported cases and over 1,700 deaths (DGHS). Today, control usually starts after people fall ill, and nobody is watching the water itself.

**StillWatch** closes that gap. A small sensor node sits above a water source, measures the water level, counts **how long the water has stood unchanged**, combines that with temperature and humidity into a **0 to 100 risk score**, and shows green, yellow or red locally and on a live map dashboard.

| | |
|---|---|
| **What** | Standing-water monitoring node plus a live risk-map dashboard |
| **Why** | Find breeding sites days before mosquitoes emerge, not after cases appear |
| **Hardware** | ESP32, HC-SR04 ultrasonic sensor, DHT22, water probe, TFT display, LEDs, buzzer |
| **Software** | C++ firmware (PlatformIO) and a Python Flask server with a Leaflet map dashboard |
| **Cost** | Estimated under BDT 2,000 per node for the parts used |
| **Status** | Working prototype: sensing, on-device scoring, WiFi reporting and live dashboard |

## Key features

- **Standing-time tracking.** The timer restarts if the water level changes by more than 1 cm, so only truly still water raises the score.
- **On-device scoring.** The ESP32 computes the risk score itself, so the display, LEDs and buzzer keep warning even without internet.
- **Local alerts.** A TFT screen shows the score, depth, temperature, humidity and standing time. Green, yellow and red LEDs plus a buzzer signal the risk level.
- **Live dashboard.** A map with colour-coded pins, a water-column risk gauge and a trend chart for each node.
- **Demo mode.** Press the BOOT button and one real second counts as one simulated hour, so the full green to red story can be shown in under a minute.
- **Safe ingestion.** API-key authentication, strict input validation and a request size limit on the server.

## How it works

<p align="center">
  <img src="assets/architecture.svg" alt="Architecture: sensors to ESP32 to WiFi to Flask server to dashboard, with local alerts on the ESP32" width="100%">
</p>

1. **Sense.** The HC-SR04 measures the distance to the water surface, a two-wire probe confirms that water is present, and the DHT22 measures temperature and humidity.
2. **Think.** The ESP32 tracks how long the level has stayed within a 1 cm tolerance and calculates the risk score.
3. **Alert.** The TFT display, LEDs and buzzer show the result on the spot.
4. **Share.** Every 10 seconds the node sends a JSON reading over HTTP, with an API key, to the Flask server, which feeds the live map dashboard.

## Risk model

<p align="center">
  <img src="assets/risk-model.svg" alt="Risk score bar from 0 to 100: Low below 35, Medium 35 to 65, High above 65" width="100%">
</p>

The score is `R = 0.5 S + 0.3 T + 0.2 H`, on a scale of 0 to 100. When no water is detected, `R = 0`.

| Signal | Meaning | Scoring |
|---|---|---|
| **S** (50%) | Standing time | hours of unchanged level &divide; 120, capped at 100% |
| **T** (30%) | Temperature | 100 at 25 to 30 &deg;C, 60 at 20 to 25 or 30 to 35 &deg;C, otherwise 20 |
| **H** (20%) | Humidity | 100 above 70%, 70 at 60 to 70%, otherwise 30 |

| Score | Level | LED | Buzzer |
|---|---|---|---|
| below 35 | Low | Green | off |
| 35 to 65 | Medium | Yellow | off |
| above 65 | High | Red | beeps once per second |

**Worked example.** A reading of 25.5 &deg;C and 69% humidity with water just detected gives `T = 100`, `H = 70` and `S = 0`, so `R = 0.5×0 + 0.3×100 + 0.2×70 = 44` (Medium). After about 50 hours of unchanged water, `S` reaches about 42 and the score passes 65 (High).

> The weights and thresholds are an initial heuristic based on the 7 to 10 day breeding cycle. They are not clinically validated and are meant to be tuned with field data.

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

| Part | Qty | Purpose |
|---|---|---|
| ESP32 DevKit | 1 | Controller, on-device risk scoring, WiFi |
| HC-SR04 ultrasonic sensor | 1 | Water level, mounted above the water (not waterproof) |
| DHT22 | 1 | Temperature and humidity |
| Two bare wire tips (water probe) | 2 | Detects whether water is present |
| TFT display (ST7735 or ILI9341, SPI) | 1 | Local readout |
| LEDs: green, yellow, red | 3 | Risk indicator |
| Active buzzer | 1 | Audible alert at High risk |
| Resistors: 4.7k, 10k, 33k, 330&Omega; | 1, 1, 1, 3 | Echo divider, probe pull-down, LED limiting |
| Breadboard, jumper wires, USB cable | - | Assembly and power |

<details>
<summary><b>Wiring and pin map (click to expand)</b></summary>

<br>

| Part and pin | ESP32 | Notes |
|---|---|---|
| TFT VCC and LED | 3V3 | |
| TFT GND | GND | |
| TFT CS | GPIO5 | |
| TFT RESET | GPIO33 | |
| TFT A0 (DC) | GPIO19 | |
| TFT SDA (MOSI) | GPIO23 | SPI data, not I2C |
| TFT SCK | GPIO18 | |
| DHT22 VCC, GND | 3V3, GND | |
| DHT22 DATA | GPIO4 | add a 10k pull-up to 3V3 for a bare 4-pin sensor |
| HC-SR04 VCC | VIN (5 V) | not 3V3 |
| HC-SR04 GND | GND | |
| HC-SR04 TRIG | GPIO26 | |
| HC-SR04 ECHO | GPIO27 | **through a divider**: ECHO &rarr; 4.7k &rarr; junction (GPIO27) &rarr; 10k &rarr; GND |
| Probe wire A | GPIO25 | powered only while reading, to limit corrosion |
| Probe wire B | GPIO34 | 33k from this pin to GND |
| Green LED | GPIO16 | through 330&Omega;, long leg towards the resistor |
| Yellow LED | GPIO17 | through 330&Omega; |
| Red LED | GPIO21 | through 330&Omega; |
| Buzzer (+) | GPIO13 | other leg to GND |
| BOOT button | GPIO0 | toggles demo mode |

> **Important:** the HC-SR04 Echo pin outputs 5 V. The 4.7k and 10k divider brings it down to about 3.4 V, which the ESP32 input can safely read. Never connect Echo directly to a GPIO pin.

**Water probe.** Fix two jumper-wire tips 1 to 2 cm apart, pointing down, with the bare metal in the water. When water bridges the tips, current flows from GPIO25 through the water to GPIO34 and the 33k resistor sets the reading. Dry tips read close to 0 and wet tips read well above 600. Plain tap water works; distilled water does not conduct.

</details>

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

# Choose your own long random key (the node must use the same one)
# Windows (PowerShell):  $env:STILLWATCH_API_KEY="your-long-random-key"
# macOS/Linux:           export STILLWATCH_API_KEY="your-long-random-key"

python app.py
```

Open <http://localhost:5000>. Find your computer's IP address (`ipconfig` or `ifconfig`) and allow port 5000 through the firewall so the ESP32 can reach it.

### 3. Flash the node

1. Open the `firmware/` folder in VS Code with the PlatformIO extension.
2. Copy `include/config.example.h` to `include/config.h` and set your WiFi name and password, `SERVER_URL` (your computer's IP), the same `API_KEY`, and `SENSOR_HEIGHT_CM`.
3. Select the environment that matches your display: `st7735` or `ili9341`.
4. Upload, then open the serial monitor at 115200 baud.

The ESP32 and the computer must be on the same network. A phone hotspot works well.

### 4. Calibrate (about 2 minutes)

- **Water level.** With the tray empty, read `dist=` in the serial monitor and set `SENSOR_HEIGHT_CM` to that value. An empty tray should then report a depth of about 0.
- **Probe.** Dry tips should read close to 0 and wet tips well above 600. Adjust `PROBE_WET_THRESHOLD` in `src/main.cpp` if needed.

## Demo: the three states

| State | What to do | Expected result |
|---|---|---|
| **Low (green)** | Empty tray, dry probe tips | `risk=0`, green LED, display shows "Water: NO" |
| **Medium (yellow)** | Add water and put both probe tips in it | `risk` about 44, yellow LED, "Water: YES" |
| **High (red)** | Keep the water still and press the **BOOT** button | footer shows DEMO, the score rises, then passes 65 and the red LED and buzzer start |

Example serial output (live mode):

```text
dist=17.0 depth=3.0 probe=4095 T=25.5 H=69 wet=1 still=0.00h risk=44 MEDIUM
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
| `POST` | `/api/data` | Node submits a reading. Requires the `X-API-Key` header. |
| `GET` | `/api/nodes` | Latest reading and online status for every node |
| `GET` | `/api/history/<node_id>` | Recent risk history for one node |
| `GET` | `/` | Live dashboard |

```bash
curl -X POST http://localhost:5000/api/data \
  -H "Content-Type: application/json" \
  -H "X-API-Key: your-long-random-key" \
  -d '{"node_id":"node-01","lat":23.8103,"lon":90.4125,"depth_cm":3.0,
       "temp_c":25.5,"hum_pct":69,"water":true,"standing_h":0.0,
       "risk":44,"level":"MEDIUM","demo":false}'
```

## Project structure

```text
StillWatch/
├── assets/                  Animated banner, architecture, risk-model and footer graphics
├── docs/images/             Prototype photo and dashboard screenshot
├── firmware/                ESP32 firmware (PlatformIO)
│   ├── include/config.example.h
│   ├── platformio.ini
│   └── src/main.cpp
├── server/                  Flask API and dashboard
│   ├── app.py
│   ├── requirements.txt
│   ├── requirements-dev.txt
│   ├── templates/index.html
│   └── tests/test_api.py
├── LICENSE
└── README.md
```

## Security

- Every reading must carry a valid `X-API-Key`; the key is compared in constant time.
- The server validates every field and rejects out-of-range values, malformed node names and oversized requests.
- WiFi credentials and the API key live in `firmware/include/config.h`, which is excluded from version control.
- The prototype uses plain HTTP on a local network. HTTPS and a separate key per node are planned for real deployments.

## Known limitations

- The HC-SR04 is not waterproof, so it is mounted above the water, never in it.
- The probe tips can corrode over time. They are powered only while a reading is taken.
- Server data is held in memory and is lost when the server restarts.
- The dashboard map shows three clearly labelled **simulated** sites next to the real node, to illustrate a city-wide network. Set `STILLWATCH_SIM=0` to hide them.
- The risk weights are a heuristic and still need calibration with real field data.

## Roadmap

- [x] Firmware: sensing, standing-time tracking, risk score, TFT, LEDs and buzzer
- [x] REST API and live map dashboard with trend chart
- [x] Working prototype sending live readings to the dashboard
- [ ] Waterproof level sensor (JSN-SR04T)
- [ ] ESP32-CAM with TinyML to detect containers likely to hold stagnant water
- [ ] Solar power and a LoRa mesh for areas without WiFi
- [ ] HTTPS, per-node keys and a persistent database
- [ ] Field calibration of the risk weights with real data
- [ ] SMS alerts in Bangla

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
