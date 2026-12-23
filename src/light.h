#pragma once
#include <Arduino.h>
#include <RTClib.h>

extern float lightCurrent;   // текущий уровень подсветки, %

void lightInit();            // LEDC + выключить
void lightFaultStarted(uint32_t nowMs);   // запомнить начало аварийного «дыхания»
void lightUpdate(uint32_t nowMs, bool faultMode, const DateTime& nowLocal, bool timeValid);
