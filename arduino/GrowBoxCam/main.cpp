#include <Arduino.h>

#include "config.h"
#include "settings.h"
#include "sensors.h"
#include "rtc.h"
#include "net.h"
#include "faults.h"
#include "light.h"
#include "pump.h"
#include "fan.h"
#include "camera.h"
#include "webui.h"

static uint32_t lastRtcCheckMs = 0;
static uint32_t lastAdsRecoveryMs = 0;

void setup() {
  Serial.begin(115200);
  Serial.println("\n--- Grow Box ---");

  settingsLoad();
  sensorsInit();
  sensorsUpdate();      // первое чтение датчиков (в т.ч. waterEmpty)
  rtcInit();

  lightInit();
  pumpInit();
  fanInit();
  cameraInit();

  netInit();            // Wi-Fi + NTP (RTC синхронизируется до начала расписания)

  // Первичная оценка аварий: если что-то не поднялось — сразу индикация
  if (faultsUpdate(rtcOk, adsOk, waterEmpty, cameraOk())) {
    lightFaultStarted(millis());
  }

  webInit();            // веб-сервер + OTA (core 0)
}

void loop() {
  uint32_t nowMs = millis();

  if (nowMs - lastRtcCheckMs > 2000UL) {
    lastRtcCheckMs = nowMs;
    rtcCheck();
  }

  if (!adsOk && nowMs - lastAdsRecoveryMs > 2000UL) {
    lastAdsRecoveryMs = nowMs;
    sensorsRecover();
  }

  sensorsUpdate();

  // Одно чтение RTC на цикл (раньше было три независимые I2C-транзакции).
  // timeValid=false означает битое чтение: модули не будут строить расписание
  // по мусорному времени (и не дёрнут подсветку).
  DateTime nowLocal;
  bool timeValid = rtcNow(nowLocal);

  if (faultsUpdate(rtcOk, adsOk, waterEmpty, cameraOk())) {
    lightFaultStarted(nowMs);
  }

  lightUpdate(nowMs, faultMode, nowLocal, timeValid);
  pumpUpdate(nowMs, faultMode, nowLocal, timeValid);
  fanUpdate(faultMode, nowLocal, timeValid);
  cameraUpdate(faultMode, nowLocal, timeValid);

  netUpdate(nowMs);

  delay(50);
}
