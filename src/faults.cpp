#include "faults.h"

uint16_t faultFlags = 0;
bool faultMode = false;

String faultDescription(uint16_t flags) {
  String s = "";
  if (flags & FAULT_RTC)    s += "модуль часов (RTC); ";
  if (flags & FAULT_ADS)    s += "модуль ADS1115; ";
  if (flags & FAULT_WATER)  s += "закончилась вода в баке; ";
  if (flags & FAULT_CAMERA) s += "камера; ";
  if (s.endsWith("; ")) s.remove(s.length() - 2);
  return s;
}

bool faultsUpdate(bool rtcOkNow, bool adsOkNow, bool waterEmptyNow, bool camOkNow) {
  uint16_t newFlags = 0;
  if (!rtcOkNow)      newFlags |= FAULT_RTC;
  if (!adsOkNow)      newFlags |= FAULT_ADS;
  if (waterEmptyNow)  newFlags |= FAULT_WATER;
  if (!camOkNow)      newFlags |= FAULT_CAMERA;

  bool justEntered = false;
  if (newFlags != faultFlags) {
    if (newFlags && !faultFlags) {
      Serial.println("FAULT: аварийный режим");
      justEntered = true;
    } else if (!newFlags && faultFlags) {
      Serial.println("FAULT: восстановление");
    } else {
      Serial.printf("FAULT flags: 0x%04X\n", newFlags);
    }
    faultFlags = newFlags;
  }
  faultMode = (faultFlags != 0);
  return justEntered;
}
