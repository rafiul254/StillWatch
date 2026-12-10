#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <TFT_eSPI.h>
#if __has_include("config.h")
#include "config.h"
#else
// Keep a clean checkout buildable; use config.h for real device credentials.
#include "config.example.h"
#endif

// ---------- Pins ----------
constexpr uint8_t PIN_DHT         = 4;
constexpr uint8_t PIN_TRIG        = 26;
constexpr uint8_t PIN_ECHO        = 27;   // through the 1k/2k voltage divider
constexpr uint8_t PIN_PROBE_PWR   = 25;   // powered only while reading
constexpr uint8_t PIN_PROBE_SENSE = 34;   // input only, 100k to GND
constexpr uint8_t PIN_LED_G       = 16;
constexpr uint8_t PIN_LED_Y       = 17;
constexpr uint8_t PIN_LED_R       = 21;
constexpr uint8_t PIN_BUZZER      = 13;
constexpr uint8_t PIN_BOOT        = 0;    // BOOT button on the DevKit = demo mode toggle

// ---------- Tunables ----------
constexpr bool     HAS_YELLOW_LED       = true;   // false: yellow is shown as green + red together
constexpr uint32_t SAMPLE_MS            = 2000;   // DHT22 needs at least 2 s between reads
constexpr uint32_t POST_MS              = 10000;
constexpr float    LEVEL_TOLERANCE_CM   = 1.0f;   // level change bigger than this = water was disturbed
constexpr float    MIN_DEPTH_CM         = 1.0f;   // ultrasonic depth that counts as "water present"
constexpr int      PROBE_WET_THRESHOLD  = 600;    // 0..4095, calibrate with the serial monitor
constexpr float    REAL_SEC_PER_HOUR    = 3600.0f;
constexpr float    DEMO_SEC_PER_HOUR    = 1.0f;   // demo mode: 1 real second = 1 simulated hour

// Risk model weights (must match the report): R = 0.5 S + 0.3 T + 0.2 H
constexpr float W_S = 0.5f, W_T = 0.3f, W_H = 0.2f;
constexpr float MEDIUM_FROM = 35.0f, HIGH_ABOVE = 65.0f;
constexpr float STANDING_FULL_HOURS = 120.0f;  // 5 days of undisturbed water = full standing score

enum Level { RISK_LOW, RISK_MEDIUM, RISK_HIGH };

// ---------- State ----------
DHT dht(PIN_DHT, DHT22);
TFT_eSPI tft;

float tempC = NAN, hum = NAN, depthCm = NAN, baselineDepth = -1.0f;
int probeRaw = 0;
bool wet = false, wasWet = false, demoMode = false, netOk = false;
uint32_t stillSinceMs = 0, lastSample = 0, lastPost = 0;
float standingH = 0.0f, risk = 0.0f;
Level level = RISK_LOW;

// ---------- Sensors ----------
float readDistanceOnce(float speedCmPerUs) {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(3);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 30000UL);
  if (us == 0) return NAN;
  return us * speedCmPerUs / 2.0f;
}

// Median of 5 readings, with speed of sound corrected for temperature
float readDistanceMedian() {
  float t = isnan(tempC) ? 25.0f : tempC;
  float speed = (331.3f + 0.606f * t) / 10000.0f;  // cm per microsecond
  float v[5];
  int n = 0;
  for (int i = 0; i < 5; i++) {
    float d = readDistanceOnce(speed);
    if (!isnan(d) && d >= 2.0f && d <= 400.0f) v[n++] = d;
    delay(30);
  }
  if (n < 3) return NAN;
  for (int i = 1; i < n; i++) {
    float key = v[i];
    int j = i - 1;
    while (j >= 0 && v[j] > key) { v[j + 1] = v[j]; j--; }
    v[j + 1] = key;
  }
  return v[n / 2];
}

// The probe is powered only during the reading to reduce corrosion
int readProbeAvg() {
  digitalWrite(PIN_PROBE_PWR, HIGH);
  delay(20);
  long sum = 0;
  for (int i = 0; i < 4; i++) { sum += analogRead(PIN_PROBE_SENSE); delay(2); }
  digitalWrite(PIN_PROBE_PWR, LOW);
  return (int)(sum / 4);
}

void sampleSensors() {
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (!isnan(t)) tempC = t;
  if (!isnan(h)) hum = h;

  float dist = readDistanceMedian();
  depthCm = isnan(dist) ? NAN : fmaxf(0.0f, SENSOR_HEIGHT_CM - dist);
  probeRaw = readProbeAvg();

  bool probeWet = probeRaw > PROBE_WET_THRESHOLD;
  wet = probeWet || (!isnan(depthCm) && depthCm >= MIN_DEPTH_CM);

  Serial.printf("dist=%.1f depth=%.1f probe=%d T=%.1f H=%.0f wet=%d ",
                dist, depthCm, probeRaw, tempC, hum, wet);
}

// ---------- Risk model ----------
void resetStanding() {
  wasWet = false;
  baselineDepth = -1.0f;
  standingH = 0.0f;
  stillSinceMs = millis();
}

// Standing time = how long the water level has stayed within the tolerance
void updateStanding() {
  uint32_t now = millis();
  if (!wet) { resetStanding(); return; }

  if (!wasWet) {
    wasWet = true;
    stillSinceMs = now;
    baselineDepth = isnan(depthCm) ? -1.0f : depthCm;
  } else if (!isnan(depthCm)) {
    if (baselineDepth < 0 || fabsf(depthCm - baselineDepth) > LEVEL_TOLERANCE_CM) {
      baselineDepth = depthCm;
      stillSinceMs = now;
    }
  }
  float secPerHour = demoMode ? DEMO_SEC_PER_HOUR : REAL_SEC_PER_HOUR;
  standingH = (now - stillSinceMs) / 1000.0f / secPerHour;
}

float scoreT(float t) {
  if (isnan(t)) return 60.0f;                       
  if (t >= 25 && t <= 30) return 100.0f;
  if ((t >= 20 && t < 25) || (t > 30 && t <= 35)) return 60.0f;
  return 20.0f;
}

float scoreH(float h) {
  if (isnan(h)) return 70.0f;
  if (h > 70) return 100.0f;
  if (h >= 60) return 70.0f;
  return 30.0f;
}

void computeRisk() {
  if (!wet) {
    risk = 0.0f;
  } else {
    float s = fminf(standingH / STANDING_FULL_HOURS, 1.0f) * 100.0f;
    risk = W_S * s + W_T * scoreT(tempC) + W_H * scoreH(hum);
  }
  level = risk > HIGH_ABOVE ? RISK_HIGH : (risk >= MEDIUM_FROM ? RISK_MEDIUM : RISK_LOW);
  Serial.printf("still=%.2fh risk=%.0f %s%s\n", standingH, risk,
                level == RISK_HIGH ? "HIGH" : (level == RISK_MEDIUM ? "MEDIUM" : "LOW"),
                demoMode ? " [DEMO]" : "");
}

const char* levelName(Level l) {
  return l == RISK_HIGH ? "HIGH" : (l == RISK_MEDIUM ? "MEDIUM" : "LOW");
}

// ---------- Outputs ----------
void driveLeds() {
  bool g = level == RISK_LOW, y = level == RISK_MEDIUM, r = level == RISK_HIGH;
  if (!HAS_YELLOW_LED && y) { g = true; r = true; }
  digitalWrite(PIN_LED_G, g);
  digitalWrite(PIN_LED_Y, HAS_YELLOW_LED ? y : LOW);
  digitalWrite(PIN_LED_R, r);
}

void driveBuzzer(uint32_t now) {
  bool on = level == RISK_HIGH && (now % 1000) < 150;  // short beep once per second
  digitalWrite(PIN_BUZZER, on);
}

void drawLine(int y, const char* text, uint16_t color, uint8_t font = 2) {
  tft.setTextColor(color, TFT_BLACK);
  tft.setTextPadding(tft.width() - 8);
  tft.drawString(text, 4, y, font);
}

void drawScreen() {
  uint16_t col = level == RISK_HIGH ? TFT_RED : (level == RISK_MEDIUM ? TFT_YELLOW : TFT_GREEN);
  char buf[40];

  snprintf(buf, sizeof buf, "%d  %s", (int)roundf(risk), levelName(level));
  drawLine(20, buf, col, 4);

  if (isnan(depthCm)) snprintf(buf, sizeof buf, "Depth -- cm");
  else snprintf(buf, sizeof buf, "Depth %.1f cm", depthCm);
  drawLine(52, buf, TFT_WHITE);

  if (isnan(tempC) || isnan(hum)) snprintf(buf, sizeof buf, "-- C   -- %%");
  else snprintf(buf, sizeof buf, "%.1f C   %.0f %%", tempC, hum);
  drawLine(68, buf, TFT_WHITE);

  snprintf(buf, sizeof buf, "Still %.1f h", standingH);
  drawLine(84, buf, TFT_WHITE);

  drawLine(100, wet ? "Water: YES" : "Water: NO", wet ? TFT_CYAN : TFT_DARKGREY);

  snprintf(buf, sizeof buf, "WiFi %s  Srv %s  %s",
           WiFi.status() == WL_CONNECTED ? "OK" : "--", netOk ? "OK" : "--",
           demoMode ? "DEMO" : "LIVE");
  drawLine(tft.height() - 10, buf, demoMode ? TFT_ORANGE : TFT_DARKGREY, 1);
}

void drawStatic() {
  tft.fillScreen(TFT_BLACK);
  tft.setTextPadding(0);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.drawString("StillWatch", 4, 0, 2);
  tft.drawFastHLine(0, 18, tft.width(), TFT_DARKGREY);
}

// ---------- Network ----------
void ensureWifi() {
  static uint32_t lastTry = 0;
  if (WiFi.status() == WL_CONNECTED) return;
  if (lastTry != 0 && millis() - lastTry < 10000) return;
  lastTry = millis();
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASS);
}

bool postReading() {
  if (WiFi.status() != WL_CONNECTED) return false;

  JsonDocument doc;
  doc["node_id"] = NODE_ID;
  doc["lat"] = NODE_LAT;
  doc["lon"] = NODE_LON;
  if (!isnan(depthCm)) doc["depth_cm"] = depthCm;
  if (!isnan(tempC)) doc["temp_c"] = tempC;
  if (!isnan(hum)) doc["hum_pct"] = hum;
  doc["water"] = wet;
  doc["standing_h"] = standingH;
  doc["risk"] = risk;
  doc["level"] = levelName(level);
  doc["demo"] = demoMode;

  String body;
  serializeJson(doc, body);

  HTTPClient http;
  http.setTimeout(4000);
  http.begin(SERVER_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-API-Key", API_KEY);
  int code = http.POST(body);
  http.end();
  Serial.printf("POST -> %d\n", code);
  return code >= 200 && code < 300;
}

// ---------- Demo button ----------
void handleButton() {
  static bool last = HIGH;
  static uint32_t lastChange = 0;
  bool now = digitalRead(PIN_BOOT);
  if (now != last && millis() - lastChange > 50) {
    lastChange = millis();
    last = now;
    if (now == LOW) {
      demoMode = !demoMode;
      resetStanding();
      Serial.printf("Demo mode %s\n", demoMode ? "ON" : "OFF");
    }
  }
}

void sampleAndUpdate() {
  sampleSensors();
  updateStanding();
  computeRisk();
  driveLeds();
  drawScreen();
}

// ---------- Arduino ----------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_PROBE_PWR, OUTPUT);
  digitalWrite(PIN_PROBE_PWR, LOW);
  pinMode(PIN_LED_G, OUTPUT);
  pinMode(PIN_LED_Y, OUTPUT);
  pinMode(PIN_LED_R, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_PROBE_SENSE, ADC_11db);

  dht.begin();
  tft.init();
  tft.setRotation(1);
  drawStatic();

  WiFi.mode(WIFI_STA);
  ensureWifi();

  // Quick LED self-test so wiring problems show up immediately
  digitalWrite(PIN_LED_G, HIGH); delay(250);
  digitalWrite(PIN_LED_Y, HIGH); delay(250);
  digitalWrite(PIN_LED_R, HIGH); delay(250);
  digitalWrite(PIN_LED_G, LOW); digitalWrite(PIN_LED_Y, LOW); digitalWrite(PIN_LED_R, LOW);

  resetStanding();
  delay(2000);  
  sampleAndUpdate();
  lastSample = millis();
}

void loop() {
  handleButton();
  ensureWifi();
  uint32_t now = millis();

  if (now - lastSample >= SAMPLE_MS) {
    lastSample = now;
    sampleAndUpdate();
  }
  if (now - lastPost >= POST_MS) {
    lastPost = now;
    netOk = postReading();
  }
  driveBuzzer(now);
}
