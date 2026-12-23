#pragma once
#include <Arduino.h>
#include <RTClib.h>

extern float pumpLevel;

void pumpInit();          // LEDC + загрузка счётчика поливов
void pumpUpdate(uint32_t nowMs, bool faultMode, const DateTime& nowLocal, bool timeValid);
uint8_t pumpWateringsToday();
uint8_t pumpWateringsLimit();
