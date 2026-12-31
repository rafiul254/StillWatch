#include <TFT_eSPI.h>
#include "display.h"
static TFT_eSPI tft;

static void line(int y, const char* text, uint16_t color, uint8_t font = 2) {
  tft.setTextColor(color, TFT_BLACK);
  tft.setTextPadding(tft.width() - 8);    // overwrites old text without flicker
  tft.drawString(text, 4, y, font);
}

void displayBegin() {
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  line(0, "StillWatch 2.0", TFT_WHITE);
  tft.drawFastHLine(0, 18, tft.width(), TFT_DARKGREY);
}

void displayUpdate(const Screen& s) {
  uint16_t col = s.confirmed ? TFT_MAGENTA : s.risk >= 65 ? TFT_RED : s.risk >= 35 ? TFT_YELLOW : TFT_GREEN;
  char b[40];
  snprintf(b, sizeof b, "%.0f  %s", s.risk,
           s.confirmed ? "CONFIRMED" : s.risk >= 65 ? "HIGH" : s.risk >= 35 ? "MEDIUM" : "LOW");
  line(21, b, col, 4);
  if (isnan(s.depth)) snprintf(b, sizeof b, "Depth -- cm");
  else snprintf(b, sizeof b, "Depth %.1f cm", s.depth);
  line(48, b, TFT_WHITE);
  if (isnan(s.temp) || isnan(s.hum)) snprintf(b, sizeof b, "-- C   -- %%");
  else snprintf(b, sizeof b, "%.1f C   %.0f %%", s.temp, s.hum);
  line(64, b, TFT_WHITE);
  snprintf(b, sizeof b, "Still %.1f h", s.standingH);
  line(80, b, TFT_WHITE);
  line(96, s.wet ? "Water: YES" : "Water: NO", s.wet ? TFT_CYAN : TFT_DARKGREY);
  if (!s.model) snprintf(b, sizeof b, "Mic model: not loaded");
  else snprintf(b, sizeof b, "Aedes confidence %.0f %%", s.vecConf * 100);
  line(112, b, TFT_LIGHTGREY, 1);
  snprintf(b, sizeof b, "Server %s   %s", s.net ? "OK" : "--", s.demo ? "DEMO" : "LIVE");
  line(tft.height() - 8, b, s.demo ? TFT_ORANGE : TFT_DARKGREY, 1);
}
