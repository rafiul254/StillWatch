#pragma once
struct Screen { float risk, depth, temp, hum, standingH, vecConf; bool wet, confirmed, demo, net, model; };
void displayBegin();
void displayUpdate(const Screen& s);
