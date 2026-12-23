#pragma once
#include <Arduino.h>
#include <RTClib.h>

extern bool rtcOk;

void rtcInit();                       // инициализация DS1307 (+ время сборки, если часы стоят)
void rtcCheck();                      // периодическая проверка работоспособности (с дебаунсом)
bool rtcSyncFromNtp();                // синхронизация RTC по NTP (нужен Wi-Fi)
bool rtcNow(DateTime& out);           // текущее время одним чтением; false, если данные невалидны
bool rtcSnapshot(DateTime& out);      // кэш последнего достоверного времени (без обращения к I2C)
