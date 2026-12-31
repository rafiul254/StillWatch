#pragma once
#include <stdint.h>
struct Vector { float ratePerHour; float conf; const char* species; };
void audioBegin();        // no-op until an Edge Impulse library is in lib/
Vector audioLatest();
bool audioReady();
