# Hardware, wiring and pin map

## Parts
| Part | Qty | Note |
|---|---|---|
| ESP32 DevKit 38-pin (WROOM, not WROVER) | 1 | WROVER uses GPIO16/17 |
| 1.8" ST7735 SPI TFT, 128x160 | 1 | |
| INMP441 I2S microphone | 1 | 3.3 V only |
| HC-SR04 | 1 | 5 V |
| DHT22 | 1 | |
| SW-420 vibration module | 1 | |
| NEO-6M GPS | 1 | optional |
| LED green, yellow, red + 330 Ω | 3 + 3 | |
| Active buzzer 3.3 V | 1 | optional |
| Resistors 4.7k, 10k (x2), 33k | | |
| 1000 µF, 10 V+ capacitor | 1 | |
| Probe tips, breadboard, wires, USB cable | | |
| Tray, funnel, box, black cloth | | mic chamber |

## Pin map
| Part pin | Connects to |
|---|---|
| TFT VCC, LED | 3V3 |
| TFT GND | GND |
| TFT CS | GPIO5 |
| TFT RESET | GPIO25 (was GPIO33 in v1) |
| TFT A0 / DC | GPIO19 |
| TFT SDA / MOSI | GPIO23 |
| TFT SCK | GPIO18 |
| INMP441 VDD / GND / L/R | 3V3 / GND / GND |
| INMP441 SCK / WS / SD | GPIO14 / GPIO32 / GPIO33 |
| HC-SR04 VCC / GND / TRIG | VIN(5V) / GND / GPIO26 |
| HC-SR04 ECHO | divider (below) to GPIO27 |
| DHT22 VCC / GND / DATA | 3V3 / GND / GPIO4, 10k DATA to 3V3 |
| Probe tip A | GPIO22 |
| Probe tip B | GPIO34, 33k to GND |
| SW-420 VCC / GND / DO | 3V3 / GND / GPIO39 |
| NEO-6M VCC / GND / TX | 3V3 or 5V per module label / GND / GPIO35 |
| Green / yellow / red LED | GPIO16 / 17 / 21, each via 330 Ω to GND |
| Buzzer + / - | GPIO13 / GND |
| Capacitor + / - | VIN(5V) / GND (stripe = minus) |

## Diagram
```
 laptop USB 5V ──► ESP32 ──VIN──┬── HC-SR04 VCC
                                └──(+)1000uF(-)── GND

 HC-SR04 ECHO ──[4.7k]──┬── GPIO27
                        └──[10k]── GND

 GPIO22 ── tip A   ~~water~~   tip B ──┬── GPIO34
                                       └──[33k]── GND

 INMP441  SCK─14  WS─32  SD─33  L/R─GND  VDD─3V3
 3V3 ──► DHT22, SW-420, INMP441        all GNDs common
```

## Build order
Test after each step with the serial monitor (115200): LEDs, TFT, probe, HC-SR04, DHT22, SW-420, GPS, microphone.
Unplug USB before changing wires. No mains, no battery. Never wire ECHO straight to a GPIO.
Keep electronics above and away from the water tray.
