#pragma once
#include <Arduino.h>

enum FaultReason : uint16_t {
  FAULT_NONE   = 0,
  FAULT_RTC    = 1 << 0,
  FAULT_ADS    = 1 << 1,
  FAULT_WATER  = 1 << 2,
  FAULT_CAMERA = 1 << 3
};

extern uint16_t faultFlags;
extern bool faultMode;

String faultDescription(uint16_t flags);

// Пересчитывает флаги аварий. Возвращает true, если авария только что началась
// (переход «нет аварий» -> «есть авария»).
bool faultsUpdate(bool rtcOkNow, bool adsOkNow, bool waterEmptyNow, bool camOkNow);
