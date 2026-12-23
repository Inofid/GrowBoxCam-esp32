#include "fan.h"
#include "config.h"
#include "settings.h"
#include "rtc.h"

static uint32_t fanDutyCurrent = 0;

void fanInit() {
  if (!ledcAttach(PIN_FAN, 15000, 8)) Serial.println("LEDC: ошибка кулера");
  ledcWrite(PIN_FAN, 0);
}

void fanUpdate(bool faultMode, const DateTime& nowLocal, bool timeValid) {
  Settings s = settingsGet();

  if (faultMode) {
    if (fanDutyCurrent != 0) {
      fanDutyCurrent = 0;
      ledcWrite(PIN_FAN, 0);
    }
    return;
  }

  if (!timeValid) return;   // нет достоверного времени — состояние кулера не меняем

  int mins = timeToMinutes(nowLocal.hour(), nowLocal.minute());
  bool fanOn = (mins >= (int)s.dawnStartHour * 60 && mins < (int)s.duskEndHour * 60);
  uint32_t targetDuty = fanOn ? s.fanDuty : 0;
  if (targetDuty != fanDutyCurrent) {
    fanDutyCurrent = targetDuty;
    ledcWrite(PIN_FAN, fanDutyCurrent);
  }
}
