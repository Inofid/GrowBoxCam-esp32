#include "light.h"
#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "rtc.h"

#include <math.h>

float lightCurrent = 0.0f;

static bool lightSuppressedByDaylight = false;
static uint32_t faultBlinkStartMs = 0;

static float approach(float current, float target, float maxStep) {
  if (current < target) {
    current += maxStep;
    if (current > target) current = target;
  } else if (current > target) {
    current -= maxStep;
    if (current < target) current = target;
  }
  return current;
}

static uint32_t brightnessToDuty(float percent, float gamma = 3.0f) {
  if (percent <= 0.0f) return 0;
  if (percent >= 100.0f) return LIGHT_DUTY_MAX;
  float norm = percent / 100.0f;              // 0..1
  float corrected = powf(norm, gamma);        // гамма-коррекция
  return (uint32_t)(corrected * (float)LIGHT_DUTY_MAX + 0.5f);
}

// Целевой уровень подсветки (0..100 %) по времени суток в минутах с долями
// (например, 7 ч 30 мин 30 с → 450.5). Дробные минуты нужны, чтобы на рассвете/закате
// яркость менялась плавно с каждым проходом loop(), а не «ступеньками» раз в минуту.
static float scheduleLightLevel(float minutesOfDay, const Settings& s) {
  const float dawnS = s.dawnStartHour * 60.0f;
  const float dawnE = s.dawnEndHour * 60.0f;
  const float duskS = s.duskStartHour * 60.0f;
  const float duskE = s.duskEndHour * 60.0f;

  if (minutesOfDay >= dawnS && minutesOfDay < dawnE) {
    float t = (dawnE > dawnS) ? (minutesOfDay - dawnS) / (dawnE - dawnS) : 1.0f;
    return 1.0f + t * 99.0f;
  }
  if (minutesOfDay >= dawnE && minutesOfDay < duskS) return 100.0f;
  if (minutesOfDay >= duskS && minutesOfDay < duskE) {
    float t = (duskE > duskS) ? (minutesOfDay - duskS) / (duskE - duskS) : 1.0f;
    return 100.0f - t * 99.0f;
  }
  return 0.0f;
}

void lightInit() {
  if (!ledcAttach(PIN_LIGHT, LIGHT_PWM_FREQ, LIGHT_PWM_BITS)) Serial.println("LEDC: ошибка подсветки");
  ledcWrite(PIN_LIGHT, 0);
}

void lightFaultStarted(uint32_t nowMs) {
  // Стартуем «дыхание» с той стороны, где сейчас подсветка: если она горела —
  // с максимума (плавное затухание), если была выключена — с нуля (плавный накал).
  faultBlinkStartMs = nowMs - (lightCurrent > 0.5f ? (FAULT_BLINK_PERIOD_MS / 2UL) : 0UL);
}

void lightUpdate(uint32_t nowMs, bool faultMode, const DateTime& nowLocal, bool timeValid) {
  Settings s = settingsGet();

  // Подавление искусственного света дневным (фоторезистор, с гистерезисом)
  if (adsOk) {
    if (!lightSuppressedByDaylight) {
      if (sens.lightRaw > s.lightThreshold + s.lightHysteresis) lightSuppressedByDaylight = true;
    } else {
      if (sens.lightRaw < s.lightThreshold - s.lightHysteresis) lightSuppressedByDaylight = false;
    }
  }

  if (faultMode) {
    // Аварийная индикация — плавное «дыхание» 0…50 % по косинусу. Уровень считается
    // из времени, а не накапливается в approach(): период не «плывёт» от загрузки
    // loop(), а фронты остаются мягкими.
    float phase = (float)((nowMs - faultBlinkStartMs) % FAULT_BLINK_PERIOD_MS) /
                  (float)FAULT_BLINK_PERIOD_MS;                  // 0..1
    float k = 0.5f - 0.5f * cosf(phase * 2.0f * PI);             // 0 → 1 → 0
    lightCurrent = FAULT_BLINK_PERCENT * k;
    ledcWrite(PIN_LIGHT, brightnessToDuty(lightCurrent));
    return;
  }

  // Цель по расписанию обновляем только при достоверном времени: при единичном
  // сбое чтения RTC подсветка не должна «прыгать» (остаётся последняя цель).
  static float lastScheduleTarget = 0.0f;
  if (timeValid) {
    float minutesOfDay = nowLocal.hour() * 60.0f + nowLocal.minute() + nowLocal.second() / 60.0f;
    lastScheduleTarget = scheduleLightLevel(minutesOfDay, s);
  }

  float finalTarget = lightSuppressedByDaylight ? 0.0f : lastScheduleTarget;

  const float LIGHT_STEP_PER_TICK = 100.0f * 50.0f / 3000.0f;
  float step_LIGHT = LIGHT_STEP_PER_TICK;
  if (lightCurrent < 10.0f && finalTarget > lightCurrent) {
    step_LIGHT *= 0.2f;   // в первые 10% яркости ползём в 5 раз медленнее
  }
  lightCurrent = approach(lightCurrent, finalTarget, step_LIGHT);
  ledcWrite(PIN_LIGHT, brightnessToDuty(lightCurrent));
}
