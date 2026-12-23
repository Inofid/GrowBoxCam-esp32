#pragma once
#include <Arduino.h>
#include <RTClib.h>

bool cameraOk();

void cameraInit();               // инициализация камеры + запуск задачи выгрузки
void cameraRequestSnapshot();    // ручной снимок (вызывается из веб-задачи)
void cameraUpdate(bool faultMode, const DateTime& nowLocal, bool timeValid);
