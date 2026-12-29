#pragma once
#include <Arduino.h>
#include <RTClib.h>

extern float lightCurrent;   // текущий уровень подсветки, %

void lightInit();            // LEDC + выключить
void lightFaultStarted(uint32_t nowMs);   // запомнить начало аварийного «дыхания»
void lightUpdate(uint32_t nowMs, bool faultMode, const DateTime& nowLocal, bool timeValid);

// Вспышка подсветки на время снимка: плавный подъём до 100 % → снимок → плавный
// возврат к прежнему уровню. Состояние ведёт lightUpdate() (без блокировки loop).
void lightShotBoostStart();  // запросить подъём (если уже 100 % — ничего не делает)
bool lightShotBoostReady();  // подсветка на 100 % и камера готова снимать
void lightShotBoostEnd();    // снимок сделан (или отменён) — плавный возврат
