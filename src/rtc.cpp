#include "rtc.h"
#include "config.h"
#include "sensors.h"   // i2cBusInit()

#include <Wire.h>
#include <time.h>

static RTC_DS1307 rtc;
bool rtcOk = false;

// Последнее достоверное время для веб-интерфейса. Обновляется только из основного
// цикла. Веб-задача читает кэш и НЕ обращается к I2C: иначе её запросы идут по шине
// одновременно с опросом датчиков и приводят к битым чтениям/ложным авариям.
static DateTime cachedTime;
static bool cachedValid = false;
static portMUX_TYPE rtcMux = portMUX_INITIALIZER_UNLOCKED;

// Счётчик подряд идущих неудачных проверок: одиночный сбой шины не должен
// включать аварийный режим (проверки идут раз в 2 с).
static uint8_t rtcFailStreak = 0;

// Опрос устройства на шине. RTClib::begin() возвращает true даже без модуля
// (он лишь вызывает Wire.begin()), поэтому наличие DS1307 проверяем отдельно.
static bool rtcProbe() {
  Wire.beginTransmission(RTC_I2C_ADDR);
  return Wire.endTransmission() == 0;
}

// Проверка правдоподобности времени. Если шина «висит», все регистры читаются как
// 0xFF, и RTClib декодирует это в 165.165.2165 165:165 — такие значения невалидны.
static bool timeLooksValid(const DateTime& t) {
  return t.year() >= 2024 && t.year() <= 2099 &&
         t.month() >= 1 && t.month() <= 12 &&
         t.day() >= 1 && t.day() <= 31 &&
         t.hour() <= 23 && t.minute() <= 59 && t.second() <= 59;
}

static void cacheUpdate(const DateTime& t, bool valid) {
  portENTER_CRITICAL(&rtcMux);
  cachedTime = t;
  cachedValid = valid;
  portEXIT_CRITICAL(&rtcMux);
}

static void cacheInvalidate() {
  portENTER_CRITICAL(&rtcMux);
  cachedValid = false;
  portEXIT_CRITICAL(&rtcMux);
}

void rtcInit() {
  rtc.begin();  // инициализирует Wire (нужен RTClib)
  if (!rtcProbe()) {
    rtcOk = false;
    cacheInvalidate();
    Serial.println("RTC DS1307: не найден (нет ответа на шине)");
    return;
  }
  if (!rtc.isrunning()) {
    rtc.adjust(DateTime(F(__DATE__), F(__TIME__)));
  }
  DateTime t = rtc.now();
  rtcOk = timeLooksValid(t);
  cacheUpdate(t, rtcOk);
  if (!rtcOk) Serial.println("RTC: неверные данные, ожидаю синхронизацию");
}

void rtcCheck() {
  bool good = false;
  DateTime t;

  if (rtcProbe()) {
    t = rtc.now();
    good = timeLooksValid(t);
  } else {
    i2cBusInit();   // попытка восстановить шину после сбоя
  }

  if (good) {
    rtcFailStreak = 0;
    cacheUpdate(t, true);
    if (!rtcOk) {
      rtcOk = true;
      Serial.println("RTC: OK");
    }
  } else {
    if (rtcFailStreak < 255) rtcFailStreak++;
    if (rtcFailStreak >= RTC_FAIL_CONFIRM) {
      if (rtcOk) {
        rtcOk = false;
        Serial.println("RTC: ОТКАЗ");
      }
      cacheInvalidate();
    }
  }
}

bool rtcSyncFromNtp() {
  Serial.println("NTP: запрос времени...");
  configTime(TZ_OFFSET_SEC, 0, NTP_SERVER);
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo, 10000)) {
    Serial.println("NTP: не удалось получить время");
    return false;
  }
  rtc.adjust(DateTime(
      timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
      timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec));

  bool ok = rtcProbe();
  if (ok) {
    DateTime t = rtc.now();
    ok = timeLooksValid(t);
    if (ok) {
      cacheUpdate(t, true);
      rtcFailStreak = 0;
      rtcOk = true;
    }
  }
  if (!ok) cacheInvalidate();

  Serial.printf("NTP: RTC %s\n", ok ? "синхронизирован" : "не отвечает");
  return ok;
}

bool rtcNow(DateTime& out) {
  if (!rtcOk) return false;

  DateTime t = rtc.now();
  if (!timeLooksValid(t)) {
    // Одиночный сбой шины не меняет статус: отказ фиксирует rtcCheck()
    // после RTC_FAIL_CONFIRM неудачных проверок подряд.
    return false;
  }
  out = t;
  cacheUpdate(t, true);
  return true;
}

bool rtcSnapshot(DateTime& out) {
  portENTER_CRITICAL(&rtcMux);
  bool valid = cachedValid;
  out = cachedTime;
  portEXIT_CRITICAL(&rtcMux);
  return valid;
}

