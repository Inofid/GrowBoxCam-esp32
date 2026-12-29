#include "pump.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "rtc.h"

#include <Preferences.h>

enum PumpState { PUMP_IDLE, PUMP_RAMP_UP, PUMP_HOLD, PUMP_RAMP_DOWN, PUMP_COOLDOWN };

static PumpState pumpState = PUMP_IDLE;
static uint32_t pumpStateStartMs = 0;
float pumpLevel = 0.0f;

// Счётчик поливов за календарный день (хранится в NVS, чтобы лимит
// соблюдался и после перезагрузки устройства).
static Preferences pumpPrefs;
static uint8_t  wateringsToday = 0;
static uint32_t wateringDay = 0;   // yyyymmdd

static uint32_t dateKey(const DateTime& t) {
  return (uint32_t)t.year() * 10000UL + (uint32_t)t.month() * 100UL + (uint32_t)t.day();
}

static void saveWateringStats() {
  pumpPrefs.begin("grow", false);
  pumpPrefs.putUInt("wday", wateringDay);
  pumpPrefs.putUChar("wcnt", wateringsToday);
  pumpPrefs.end();
}

static uint32_t drySinceMs = 0;   // с какого момента почва непрерывно «сухая»

void pumpInit() {
  if (!ledcAttach(PIN_PUMP, 5000, 8)) Serial.println("LEDC: ошибка насоса");
  ledcWrite(PIN_PUMP, 0);

  pumpPrefs.begin("grow", true);
  wateringDay = pumpPrefs.getUInt("wday", 0);
  wateringsToday = pumpPrefs.getUChar("wcnt", 0);
  pumpPrefs.end();
}

uint8_t pumpWateringsToday() {
  return wateringsToday;
}

uint8_t pumpWateringsLimit() {
  return MAX_WATERINGS_PER_DAY;
}

void pumpUpdate(uint32_t nowMs, bool faultMode, const DateTime& nowLocal, bool timeValid) {
  Settings s = settingsGet();

  // Счётчик привязан к календарной дате RTC и сбрасывается в полночь.
  // При недостоверном времени дату не трогаем (состояние насоса живёт на millis()).
  if (timeValid) {
    uint32_t today = dateKey(nowLocal);
    if (today != wateringDay) {
      wateringDay = today;
      wateringsToday = 0;
      saveWateringStats();
    }
  }

  uint32_t waterMs = s.waterDuration * 1000UL;
  if (waterMs < 1000UL) waterMs = 1000UL;   // защита от деления на ноль

  // Максимальный напор (10..100 %): ограничивает ШИМ насоса — 100 % бывает слишком много.
  float maxLevel = (float)s.pumpMaxPercent;
  if (maxLevel < 10.0f) maxLevel = 10.0f;
  if (maxLevel > 100.0f) maxLevel = 100.0f;

  // Защита от случайных прикосновений к почве: «сухо» должно держаться непрерывно
  // SOIL_DRY_CONFIRM_MS по медианному значению, иначе насос не запускаем.
  // Палец/капля меняют ёмкость датчика лишь на секунды — подтверждение не наберётся.
  bool dryConfirmed = false;
  if (!faultMode && pumpState == PUMP_IDLE && adsOk && sens.soilRaw > s.soilThreshold) {
    if (drySinceMs == 0) drySinceMs = nowMs;
    dryConfirmed = (nowMs - drySinceMs) >= SOIL_DRY_CONFIRM_MS;
  } else {
    drySinceMs = 0;
  }

  if (faultMode) {
    if (pumpState != PUMP_IDLE || pumpLevel > 0.0f) Serial.println("Полив: остановлен (авария)");
    pumpState = PUMP_IDLE;
    pumpLevel = 0.0f;
  } else {
    switch (pumpState) {
      case PUMP_IDLE:
        if (dryConfirmed && !waterEmpty) {
          if (wateringsToday >= MAX_WATERINGS_PER_DAY) {
            // суточный лимит исчерпан — ждём следующего дня (без спама в лог)
          } else {
            wateringsToday++;
            saveWateringStats();
            Serial.printf("Полив %u/%u, %lu с (сухость подтверждена)\n", wateringsToday,
                          (unsigned)MAX_WATERINGS_PER_DAY, (unsigned long)s.waterDuration);
            pumpState = PUMP_RAMP_UP;
            pumpStateStartMs = nowMs;
          }
        }
        break;

      case PUMP_RAMP_UP: {
          uint32_t half = waterMs / 2;
          float t = (nowMs - pumpStateStartMs) / (float)half;
          if (t >= 1.0f) {
            t = 1.0f;
            pumpState = PUMP_HOLD;
            pumpStateStartMs = nowMs;
          }
          pumpLevel = t * maxLevel;
          break;
        }

      case PUMP_HOLD:
        if (nowMs - pumpStateStartMs >= waterMs / 2) {
          pumpState = PUMP_RAMP_DOWN;
          pumpStateStartMs = nowMs;
        }
        break;

      case PUMP_RAMP_DOWN: {
          uint32_t half = waterMs / 2;
          float t = (nowMs - pumpStateStartMs) / (float)half;
          if (t >= 1.0f) {
            pumpLevel = 0.0f;
            pumpState = PUMP_COOLDOWN;
            pumpStateStartMs = nowMs;
          } else {
            pumpLevel = (1.0f - t) * maxLevel;
          }
          break;
        }

      case PUMP_COOLDOWN:
        if (nowMs - pumpStateStartMs >= PUMP_COOLDOWN_MS) pumpState = PUMP_IDLE;
        break;
    }
  }

  // Настройку могли уменьшить прямо во время полива — не превышаем максимум
  if (pumpLevel > maxLevel) pumpLevel = maxLevel;

  ledcWrite(PIN_PUMP, (uint32_t)(pumpLevel * 255.0f / 100.0f));
}
