#include <Arduino.h>
#include "audio.h"
#if __has_include(<stillwatch_inferencing.h>)
#include <stillwatch_inferencing.h>
#include <driver/i2s.h>

// 1 s window, 0.5 s hop. Band limits (100-1000 Hz) are set in the Edge Impulse MFE block.
static int16_t win[EI_CLASSIFIER_RAW_SAMPLE_COUNT];
static const size_t HOP = EI_CLASSIFIER_RAW_SAMPLE_COUNT / 2;
static uint32_t hits[256]; static uint16_t head = 0;
static volatile float lastConf = 0; static volatile uint32_t lastHit = 0;
static const char* volatile lastSpecies = "";

static int getData(size_t off, size_t len, float* out) {
  return ei::numpy::int16_to_float(win + off, out, len);
}

static void task(void*) {
  float p[3] = {0}; uint8_t n = 0; bool active = false;
  for (;;) {
    memmove(win, win + HOP, HOP * sizeof(int16_t));
    for (size_t i = 0; i < HOP;) {
      int32_t raw[256]; size_t got = 0;
      size_t want = min((size_t)256, HOP - i);
      i2s_read(I2S_NUM_0, raw, want * 4, &got, portMAX_DELAY);
      for (size_t k = 0; k < got / 4; k++) win[HOP + i++] = constrain(raw[k] >> 14, -32768, 32767);
    }
    signal_t sig; sig.total_length = EI_CLASSIFIER_RAW_SAMPLE_COUNT; sig.get_data = &getData;
    ei_impulse_result_t r;
    if (run_classifier(&sig, &r, false) != EI_IMPULSE_OK) continue;
    float female = 0, best = 0; const char* who = "";
    for (size_t c = 0; c < EI_CLASSIFIER_LABEL_COUNT; c++) {
      if (strncmp(r.classification[c].label, "aedes", 5)) continue;  // female Aedes labels only
      float v = r.classification[c].value; female += v;
      if (v > best) { best = v; who = r.classification[c].label; }
    }
    p[n++ % 3] = female;
    float avg = (p[0] + p[1] + p[2]) / 3;
    if (avg >= 0.8f && !active) {
      active = true; hits[head++ % 256] = millis() | 1;
      lastConf = avg; lastHit = millis(); lastSpecies = who;
    } else if (avg < 0.5f) active = false;
  }
}

void audioBegin() {
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  cfg.sample_rate = 16000;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.dma_buf_count = 8; cfg.dma_buf_len = 256;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = 14; pins.ws_io_num = 32;
  pins.data_out_num = I2S_PIN_NO_CHANGE; pins.data_in_num = 33;
  i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr);
  i2s_set_pin(I2S_NUM_0, &pins);
  xTaskCreatePinnedToCore(task, "audio", 8192, nullptr, 2, nullptr, 0);
}

Vector audioLatest() {
  uint32_t now = millis(); int count = 0;
  for (int i = 0; i < 256; i++) if (hits[i] && now - hits[i] < 3600000UL) count++;
  bool recent = lastHit && now - lastHit < 600000UL;   // a detection stays valid 10 min
  return { (float)count, recent ? lastConf : 0, recent ? lastSpecies : "" };
}
bool audioReady() { return true; }
#else
void audioBegin() {}
Vector audioLatest() { return {0, 0, ""}; }
bool audioReady() { return false; }
#endif
