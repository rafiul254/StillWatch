// StillWatch 2.0: habitat risk + acoustic vector confirmation
#include <Arduino.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <TinyGPSPlus.h>
#include <time.h>
#include "config.h"
#include "audio.h"
#include "display.h"
#include "net.h"

enum { PROBE_PWR = 22, PROBE_IN = 34, TRIG = 26, ECHO_PIN = 27, DHT_PIN = 4,
       LED_G = 16, LED_Y = 17, LED_R = 21, BUZZ = 13, GPS_RX = 35, VIB = 39, BOOT = 0 };

DHT dht(DHT_PIN, DHT22);
TinyGPSPlus gps;
volatile uint32_t pulses = 0;
void IRAM_ATTR onVib() { pulses++; }

float tempC = NAN, hum = NAN, depth = NAN, baseDepth = -1, standingH = 0, risk = 0;
double lat = NODE_LAT, lon = NODE_LON;
bool wet = false, demo = false, confirmed = false;
uint32_t stillSince = 0, lastDisturb = 0, seq = 0;
int disturbCount = 0;
const char* event = "";

float distanceCm() {
  float v[5]; int n = 0;
  float speed = (331.3f + 0.606f * (isnan(tempC) ? 25 : tempC)) / 10000.0f;
  for (int i = 0; i < 5; i++) {
    digitalWrite(TRIG, LOW); delayMicroseconds(3);
    digitalWrite(TRIG, HIGH); delayMicroseconds(10); digitalWrite(TRIG, LOW);
    unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000UL);
    float d = us * speed / 2;
    if (d >= 2 && d <= 400) v[n++] = d;
    delay(30);
  }
  if (n < 3) return NAN;
  for (int i = 1; i < n; i++)
    for (int j = i; j > 0 && v[j] < v[j - 1]; j--) { float t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
  return v[n / 2];
}

int probeRead() {
  digitalWrite(PROBE_PWR, HIGH); delay(20);
  int x = analogRead(PROBE_IN);
  digitalWrite(PROBE_PWR, LOW);          // powered only while reading
  return x;
}

float scoreT(float t) {
  if (isnan(t)) return 60;
  if (t >= 25 && t <= 30) return 100;
  return (t >= 20 && t <= 35) ? 60 : 20;
}
float scoreH(float h) { return isnan(h) ? 70 : h > 70 ? 100 : h >= 60 ? 70 : 30; }

void sample() {
  Weather w = netWeather();
  float t = dht.readTemperature(), h = dht.readHumidity();
  tempC = isnan(t) ? w.temp : t;
  hum = isnan(h) ? w.hum : h;
  float d = distanceCm();
  depth = isnan(d) ? NAN : max(0.0f, SENSOR_HEIGHT_CM - d);
  int probe = probeRead();
  bool was = wet;
  wet = probe > PROBE_WET_THRESHOLD || (!isnan(depth) && depth >= 1.0f);

  uint32_t now = millis();
  if (!wet) { baseDepth = -1; stillSince = now; }
  else if (!was || (!isnan(depth) && (baseDepth < 0 || fabsf(depth - baseDepth) > 1.0f))) {
    baseDepth = isnan(depth) ? -1 : depth; stillSince = now;
  }
  standingH = wet ? (now - stillSince) / 1000.0f / (demo ? 1.0f : 3600.0f) : 0;

  // SW-420: water removed soon after a disturbance = verified intervention
  if (was && !wet && lastDisturb && now - lastDisturb < 30000) event = "VERIFIED";

  float s = min(standingH / 120.0f, 1.0f) * 100;
  float r = min(w.rain / 10.0f, 1.0f) * 100;
  risk = wet ? W_S * s + W_T * scoreT(tempC) + W_H * scoreH(hum) + W_R * r : 0;
  confirmed = risk >= 65 && audioLatest().conf >= 0.8f;
  Serial.printf("dist=%.1f probe=%d T=%.1f H=%.0f still=%.1fh risk=%.0f tier=%s\n", d, probe,
                tempC, hum, standingH, risk, confirmed ? "CONFIRMED" : risk >= 65 ? "HABITAT" : "NORMAL");
  displayUpdate({risk, depth, tempC, hum, standingH, audioLatest().conf,
                 wet, confirmed, demo, netOk(), audioReady()});
}

void report() {
  Vector v = audioLatest();
  Weather w = netWeather();
  JsonDocument doc;
  time_t ts = time(nullptr);
  doc["node_id"] = NODE_ID; doc["seq"] = ++seq;
  doc["ts"] = ts > 1700000000 ? (long)ts : 0;
  doc["lat"] = lat; doc["lon"] = lon; doc["gps_fix"] = gps.location.isValid();
  if (!isnan(depth)) doc["depth_cm"] = depth;
  if (!isnan(tempC)) doc["temp_c"] = tempC;
  if (!isnan(hum)) doc["hum_pct"] = hum;
  doc["rain_mm"] = w.rain; doc["water"] = wet;
  doc["standing_h"] = standingH; doc["habitat_risk"] = risk;
  doc["vector_rate_f"] = v.ratePerHour; doc["vector_conf"] = v.conf;
  doc["species"] = v.species; doc["model"] = audioReady();
  doc["tier"] = confirmed ? "CONFIRMED" : risk >= 65 ? "HABITAT" : "NORMAL";
  doc["event"] = event; doc["disturb"] = disturbCount; doc["demo"] = demo;
  String body; serializeJson(doc, body);
  netSubmit(body);
  event = ""; disturbCount = 0;
}

void setup() {
  Serial.begin(115200);
  for (int p : {PROBE_PWR, TRIG, LED_G, LED_Y, LED_R, BUZZ}) pinMode(p, OUTPUT);
  pinMode(ECHO_PIN, INPUT); pinMode(VIB, INPUT); pinMode(BOOT, INPUT_PULLUP);
  for (int p : {LED_G, LED_Y, LED_R}) { digitalWrite(p, HIGH); delay(250); digitalWrite(p, LOW); }
  dht.begin();
  displayBegin();
  Serial2.begin(9600, SERIAL_8N1, GPS_RX, -1);
  attachInterrupt(digitalPinToInterrupt(VIB), onVib, CHANGE);
  netBegin();
  audioBegin();
  stillSince = millis();
}

void loop() {
  static uint32_t lastSample = 0, lastPost = 0, lastVib = 0, lastGps = 0;
  static bool lastBtn = HIGH;
  uint32_t now = millis();

  while (Serial2.available()) gps.encode(Serial2.read());
  if (gps.location.isValid() && (lastGps == 0 || now - lastGps > 60000)) {
    lastGps = now; lat = gps.location.lat(); lon = gps.location.lng();
  }

  bool btn = digitalRead(BOOT);
  if (btn == LOW && lastBtn == HIGH) { demo = !demo; stillSince = now; Serial.printf("demo=%d\n", demo); delay(50); }
  lastBtn = btn;

  if (now - lastVib >= 2000) {             // 3+ edges in 2 s = disturbance
    lastVib = now;
    noInterrupts(); uint32_t n = pulses; pulses = 0; interrupts();
    if (n >= 3) { lastDisturb = now; disturbCount++; if (wet && !*event) event = "TAMPER"; }
  }

  if (now - lastSample >= 5000 || (demo && now - lastSample >= 1000)) { lastSample = now; sample(); }
  if (now - lastPost >= 10000 || !strcmp(event, "VERIFIED")) { lastPost = now; report(); }

  digitalWrite(LED_G, risk < 35);
  digitalWrite(LED_Y, risk >= 35 && risk < 65);
  digitalWrite(LED_R, risk >= 65);
  digitalWrite(BUZZ, risk >= 65 && now % (confirmed ? 400 : 1000) < 150);
}
