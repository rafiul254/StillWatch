#include <WiFi.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <mbedtls/md.h>
#include <time.h>
#include "net.h"
#include "config.h"

static QueueHandle_t inbox;
static Preferences prefs;
static String prevHash;
static Weather wx;
static volatile bool ok = false;
static const char* QFILE = "/q.txt";

static String hmacHex(const String& msg) {
  uint8_t d[32]; char hex[65];
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256),
                  (const uint8_t*)API_KEY, strlen(API_KEY),
                  (const uint8_t*)msg.c_str(), msg.length(), d);
  for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", d[i]);
  return String(hex);
}

// line = prevHash \t hash \t body
static bool post(const String& line) {
  int a = line.indexOf('\t'), b = line.indexOf('\t', a + 1);
  if (a < 0 || b < 0) return true;                 // corrupt line: drop it
  if (WiFi.status() != WL_CONNECTED) return false;
  HTTPClient http; http.setTimeout(5000);
  http.begin(SERVER_URL);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Node-ID", NODE_ID);
  http.addHeader("X-API-Key", API_KEY);
  http.addHeader("X-Prev-Hash", line.substring(0, a));
  http.addHeader("X-Hash", line.substring(a + 1, b));
  int code = http.POST(line.substring(b + 1));
  if (code == 200) {
    JsonDocument doc;
    if (!deserializeJson(doc, http.getString()) && doc["weather"].is<JsonObject>()) {
      wx.temp = doc["weather"]["temp"] | NAN;
      wx.hum  = doc["weather"]["hum"]  | NAN;
      wx.rain = doc["weather"]["rain"] | 0.0f;
    }
  }
  http.end();
  Serial.printf("POST %d\n", code);
  return code == 200 || code == 400;               // 400 can never succeed: drop
}

static void enqueue(const String& line) {
  File f = LittleFS.open(QFILE, "a");
  if (f && f.size() < 200000) f.println(line);
  if (f) f.close();
}

static void flush() {
  if (!LittleFS.exists(QFILE)) return;
  File in = LittleFS.open(QFILE, "r"), rest;
  while (in.available()) {
    String line = in.readStringUntil('\n'); line.trim();
    if (!rest && post(line)) continue;             // keep order: stop at first failure
    if (!rest) rest = LittleFS.open("/q.tmp", "w");
    rest.println(line);
  }
  in.close(); LittleFS.remove(QFILE);
  if (rest) { rest.close(); LittleFS.rename("/q.tmp", QFILE); }
}

static void task(void*) {
  uint32_t lastTry = 0, lastFlush = 0;
  for (;;) {
    if (WiFi.status() != WL_CONNECTED && millis() - lastTry > 10000) {
      lastTry = millis(); WiFi.disconnect(); WiFi.begin(WIFI_SSID, WIFI_PASS);
    }
    char* body = nullptr;
    if (xQueueReceive(inbox, &body, pdMS_TO_TICKS(500))) {
      String h = hmacHex(prevHash + body);
      String line = prevHash + "\t" + h + "\t" + body;
      free(body);
      prevHash = h; prefs.putString("prev", h);
      bool queued = LittleFS.exists(QFILE);
      if (queued || !(ok = post(line))) enqueue(line);
    }
    if (WiFi.status() == WL_CONNECTED && millis() - lastFlush > 5000) {
      lastFlush = millis();
      if (LittleFS.exists(QFILE)) { flush(); ok = !LittleFS.exists(QFILE); }
    }
    if (WiFi.status() != WL_CONNECTED) ok = false;
  }
}

void netBegin() {
  LittleFS.begin(true);
  prefs.begin("sw", false);
  prevHash = prefs.getString("prev", "0");
  WiFi.mode(WIFI_STA); WiFi.begin(WIFI_SSID, WIFI_PASS);
  configTime(0, 0, "pool.ntp.org");
  inbox = xQueueCreate(6, sizeof(char*));
  xTaskCreatePinnedToCore(task, "net", 8192, nullptr, 1, nullptr, 0);
}

void netSubmit(const String& json) {
  char* c = strdup(json.c_str());
  if (c && !xQueueSend(inbox, &c, 0)) free(c);
}
Weather netWeather() { return wx; }
bool netOk() { return ok; }
