#pragma once
#include <Arduino.h>

// ======================= НАСТРОЙКИ (Wi-Fi, сервер, OTA) =======================
// Значения берутся из первого найденного источника:
//   1) secrets.h — личный файл, в git не попадает (шаблон: secrets.example.h):
//        PlatformIO:  include/secrets.h
//        Arduino IDE: secrets.h в папке скетча (не обязательно)
//   2) GrowBoxCam.ino — Arduino IDE: настройки прямо в скетче, создавать файлы не нужно
//   3) заглушки ниже — чтобы проект собирался «из коробки»
#if __has_include("secrets.h")
#include "secrets.h"
#elif __has_include("GrowBoxCam.ino")
#include "GrowBoxCam.ino"
#else
#warning "Настройки не заданы: используются заглушки (secrets.h или GrowBoxCam.ino)"
#endif

#ifndef WIFI_SSID
#define WIFI_SSID "your-wifi-ssid"
#endif
#ifndef WIFI_PASS
#define WIFI_PASS "your-wifi-password"
#endif
#ifndef SERVER_URL
#define SERVER_URL "http://192.168.1.10:8080/upload"
#endif
#ifndef OTA_HOSTNAME
#define OTA_HOSTNAME "growbox-cam"
#endif
#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""
#endif

// ======================= ПИНЫ =======================
constexpr uint8_t I2C_SDA = 14;
constexpr uint8_t I2C_SCL = 13;

constexpr uint8_t PIN_LIGHT = 12;
constexpr uint8_t PIN_PUMP  = 4;
constexpr uint8_t PIN_FAN   = 15;

// Камера AI-Thinker
constexpr int PWDN_GPIO_NUM  = 32;
constexpr int RESET_GPIO_NUM = -1;
constexpr int XCLK_GPIO_NUM  = 0;
constexpr int SIOD_GPIO_NUM  = 26;
constexpr int SIOC_GPIO_NUM  = 27;
constexpr int Y9_GPIO_NUM    = 35;
constexpr int Y8_GPIO_NUM    = 34;
constexpr int Y7_GPIO_NUM    = 39;
constexpr int Y6_GPIO_NUM    = 36;
constexpr int Y5_GPIO_NUM    = 21;
constexpr int Y4_GPIO_NUM    = 19;
constexpr int Y3_GPIO_NUM    = 18;
constexpr int Y2_GPIO_NUM    = 5;
constexpr int VSYNC_GPIO_NUM = 25;
constexpr int HREF_GPIO_NUM  = 23;
constexpr int PCLK_GPIO_NUM  = 22;

// ======================= ВРЕМЯ =======================
constexpr const char* NTP_SERVER = "pool.ntp.org";
constexpr int32_t  TZ_OFFSET_SEC = 3 * 3600;
constexpr uint32_t NTP_SYNC_INTERVAL_DAYS = 1;
constexpr uint32_t NTP_RETRY_MS = 600000UL;
constexpr uint32_t WIFI_CONNECT_TIMEOUT_MS = 20000UL;
constexpr uint32_t WIFI_RETRY_MS = 30000UL;

// ======================= ДАТЧИКИ =======================
constexpr uint8_t  ADS_ADDR = 0x48;
constexpr uint8_t  RTC_I2C_ADDR = 0x68;   // DS1307/DS3231
constexpr uint16_t I2C_TIMEOUT_MS = 50;
constexpr float    ADC_MAX_RAW = 32767.0f;
// Сколько подряд неудачных проверок RTC (раз в 2 с) считать отказом:
// одиночный сбой шины не должен включать аварийный режим.
constexpr uint8_t  RTC_FAIL_CONFIRM = 3;

// ======================= ПОДСВЕТКА =======================
constexpr uint32_t LIGHT_PWM_FREQ = 4000; // частота ШИМ подсветки
constexpr uint8_t  LIGHT_PWM_BITS = 13;   // разрядность ШИМ подсветки
constexpr uint32_t LIGHT_DUTY_MAX = (1u << LIGHT_PWM_BITS) - 1u;   // 8191
constexpr float    FAULT_BLINK_PERCENT = 50.0f; // максимальная яркость при мигании (0-50%)
// Период аварийного «дыхания» подсветки, мс (полный цикл 0 → 50 % → 0).
constexpr uint32_t FAULT_BLINK_PERIOD_MS = 2000UL; // 2 сек

// ======================= ПОЛИВ =======================
constexpr uint8_t  MAX_WATERINGS_PER_DAY = 2;          // не более двух поливов в сутки
constexpr uint32_t PUMP_COOLDOWN_MS = 10UL * 60UL * 1000UL;
// Защита от ложных сигналов датчика влажности почвы 
// Если коснуться пальцем почвы, меняется её электроёмкость, что может привести к ложному срабатыванию автополива
//  - медианный фильтр по последним отсчётам гасит одиночные выбросы;
//  - насос запускается, только если «сухо» держится непрерывно "SOIL_DRY_CONFIRM_MS" мсек.
constexpr uint8_t  SOIL_MEDIAN_SIZE = 7;
constexpr uint32_t SOIL_DRY_CONFIRM_MS = 30000UL;

// ======================= СЪЁМКА / ВЫГРУЗКА =======================
constexpr uint8_t  CAPTURE_INTERVAL_MIN = 1;
constexpr uint8_t  UPLOAD_QUEUE_LEN = 2;
constexpr int32_t  HTTP_CONNECT_TIMEOUT_MS = 3000;
constexpr uint16_t HTTP_READ_TIMEOUT_MS = 5000;

// ======================= ВСПОМОГАТЕЛЬНОЕ =======================
inline int timeToMinutes(int h, int m) {
  return h * 60 + m;
}
