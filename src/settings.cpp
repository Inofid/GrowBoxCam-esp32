#include "settings.h"
#include "config.h"

#include <Preferences.h>

// Текущие настройки. Доступ — только через settingsGet()/settingsSet(),
// чтобы не читать структуру в момент её обновления из веб-задачи.
static Settings cfg;
static portMUX_TYPE cfgMux = portMUX_INITIALIZER_UNLOCKED;
static Preferences prefs;

static float clampF(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

Settings settingsGet() {
  portENTER_CRITICAL(&cfgMux);
  Settings s = cfg;
  portEXIT_CRITICAL(&cfgMux);
  return s;
}

void settingsSet(const Settings& s) {
  portENTER_CRITICAL(&cfgMux);
  cfg = s;
  portEXIT_CRITICAL(&cfgMux);
}

void settingsLoad() {
  Settings s = settingsGet();

  prefs.begin("grow", true);
  s.lightThreshold     = prefs.getFloat("lightThr", s.lightThreshold);
  s.lightHysteresis    = prefs.getFloat("lightHyst", s.lightHysteresis);
  s.soilThreshold      = prefs.getFloat("soilThr", s.soilThreshold);
  s.waterTankThreshold = prefs.getFloat("waterThr", s.waterTankThreshold);
  s.waterDuration      = prefs.getUInt("waterMs", s.waterDuration);
  s.pumpMaxPercent     = prefs.getUChar("pumpMax", s.pumpMaxPercent);
  s.fanDuty            = prefs.getUChar("fanDuty", s.fanDuty);
  s.dawnStartHour      = prefs.getUChar("dawnS", s.dawnStartHour);
  s.dawnEndHour        = prefs.getUChar("dawnE", s.dawnEndHour);
  s.duskStartHour      = prefs.getUChar("duskS", s.duskStartHour);
  s.duskEndHour        = prefs.getUChar("duskE", s.duskEndHour);
  s.captureIntervalMin = prefs.getUChar("capMin", s.captureIntervalMin);
  s.shotLightBoost     = prefs.getBool("shotBoost", s.shotLightBoost);
  prefs.end();

  // Защита от мусора в NVS
  s.lightThreshold     = clampF(s.lightThreshold, 0.0f, ADC_MAX_RAW);
  s.lightHysteresis    = clampF(s.lightHysteresis, 0.0f, 5000.0f);
  s.soilThreshold      = clampF(s.soilThreshold, 0.0f, ADC_MAX_RAW);
  s.waterTankThreshold = clampF(s.waterTankThreshold, 0.0f, ADC_MAX_RAW);
  if (s.waterDuration < 3) s.waterDuration = 3;
  if (s.waterDuration > 30) s.waterDuration = 30;
  if (s.pumpMaxPercent < 10) s.pumpMaxPercent = 10;
  if (s.pumpMaxPercent > 100) s.pumpMaxPercent = 100;
  if (s.dawnStartHour > 23) s.dawnStartHour = 23;
  if (s.dawnEndHour > 23) s.dawnEndHour = 23;
  if (s.duskStartHour > 23) s.duskStartHour = 23;
  if (s.duskEndHour > 23) s.duskEndHour = 23;
  if (s.captureIntervalMin < 1) s.captureIntervalMin = 1;
  if (s.captureIntervalMin > 60) s.captureIntervalMin = 60;

  settingsSet(s);
}

void settingsSave() {
  Settings s = settingsGet();
  prefs.begin("grow", false);
  prefs.putFloat("lightThr", s.lightThreshold);
  prefs.putFloat("lightHyst", s.lightHysteresis);
  prefs.putFloat("soilThr", s.soilThreshold);
  prefs.putFloat("waterThr", s.waterTankThreshold);
  prefs.putUInt("waterMs", s.waterDuration);
  prefs.putUChar("pumpMax", s.pumpMaxPercent);
  prefs.putUChar("fanDuty", s.fanDuty);
  prefs.putUChar("dawnS", s.dawnStartHour);
  prefs.putUChar("dawnE", s.dawnEndHour);
  prefs.putUChar("duskS", s.duskStartHour);
  prefs.putUChar("duskE", s.duskEndHour);
  prefs.putUChar("capMin", s.captureIntervalMin);
  prefs.putBool("shotBoost", s.shotLightBoost);
  prefs.end();
}
