#pragma once
#include <Arduino.h>
struct Weather { float temp = NAN, hum = NAN, rain = 0; };
void netBegin();
void netSubmit(const String& json);   // sign, send, or keep in the offline queue
Weather netWeather();
bool netOk();
