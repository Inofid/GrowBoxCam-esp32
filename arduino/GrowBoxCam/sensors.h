#pragma once
#include <Arduino.h>

// Показания датчиков (ADS1115).
struct SensorData {
  float soilRaw        = 0.0f;   // A3 — влажность почвы (медианный фильтр, используется логикой)
  float soilRawInstant = 0.0f;   // A3 — мгновенный отсчёт до фильтра (диагностика)
  float waterRaw       = 0.0f;   // A0 — датчик уровня в баке
  float lightRaw       = 0.0f;   // A1 — фоторезистор
  float batteryVoltage = 0.0f;   // A2 — батарейка RTC (через делитель)
  float soilPercent    = 0.0f;   // влажность почвы, %
};

extern SensorData sens;
extern bool adsOk;
extern bool waterEmpty;

void sensorsInit();      // I2C + ADS1115
void sensorsUpdate();    // чтение каналов, расчёт процентов и waterEmpty
void sensorsRecover();   // попытка восстановить ADS1115 после сбоя I2C
void i2cBusInit();       // (пере)инициализация шины I2C (используется и модулем RTC)
