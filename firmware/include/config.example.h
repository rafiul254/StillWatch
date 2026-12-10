#pragma once
// Copy this file to include/config.h and edit the values.
// config.h is listed in .gitignore so your WiFi password and key stay private.

#define WIFI_SSID  "your-wifi-or-phone-hotspot"
#define WIFI_PASS  "your-wifi-password"

// IP address of the laptop that runs server/app.py (see README)
#define SERVER_URL "http://192.168.0.10:5000/api/data"

// Must match the STILLWATCH_API_KEY you set when starting the server
#define API_KEY    "change-this-long-random-key"

#define NODE_ID    "node-01"
#define NODE_LAT   23.8103f
#define NODE_LON   90.4125f

// Distance from the ultrasonic sensor to the EMPTY bottom of the tray, in cm.
// Measure it with the tray empty (the serial monitor prints "dist=").
// Must be at least 5 cm so the sensor stays above the water.
#define SENSOR_HEIGHT_CM 20.0f
