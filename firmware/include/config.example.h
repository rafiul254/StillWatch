#pragma once
// Copy to config.h (gitignored) and edit.
#define WIFI_SSID   "your-hotspot"
#define WIFI_PASS   "your-password"
#define SERVER_URL  "http://192.168.0.10:5000/api/data"
#define NODE_ID     "sw-01"
#define API_KEY     "long-random-key-for-sw-01"
#define NODE_LAT    23.8103   // used until GPS gets a fix
#define NODE_LON    90.4125
#define SENSOR_HEIGHT_CM 20.0f  // HC-SR04 to empty tray bottom
#define PROBE_WET_THRESHOLD 600
// Habitat weights: standing, temperature, humidity, rain (see ml/calibrate.py)
#define W_S 0.45f
#define W_T 0.25f
#define W_H 0.15f
#define W_R 0.15f
