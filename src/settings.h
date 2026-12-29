#pragma once
#include <Arduino.h>

// Настройки, изменяемые из веб-интерфейса. Хранятся в NVS (namespace "grow").
struct Settings {
  float    lightThreshold     = 2000.0f;    // порог отключения подсветки (фоторезистор)
  float    lightHysteresis    = 300.0f;     // гистерезис подсветки
  float    soilThreshold      = 16000.0f;   // порог начала полива (сырое значение ADS)
  float    waterTankThreshold = 20000.0f;   // порог «нет воды» в баке
  uint32_t waterDuration      = 3;          // длительность полива, сек
  uint8_t  pumpMaxPercent     = 100;        // максимальный напор насоса, % (10..100)
  uint8_t  fanDuty            = 250;        // скорость кулера (0..255)
  uint8_t  dawnStartHour      = 7;
  uint8_t  dawnEndHour        = 9;
  uint8_t  duskStartHour      = 19;
  uint8_t  duskEndHour        = 21;
  uint8_t  captureIntervalMin = 1;          // интервал снимков, мин
  bool     shotLightBoost     = true;       // вспышка подсветки (100 %) на время снимка
};

Settings settingsGet();                 // потокобезопасная копия настроек
void     settingsSet(const Settings& s);// запись под мьютексом
void     settingsLoad();                // NVS -> настройки (с проверкой диапазонов)
void     settingsSave();                // настройки -> NVS
