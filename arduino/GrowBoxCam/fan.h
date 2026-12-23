#pragma once
#include <Arduino.h>
#include <RTClib.h>

void fanInit();
void fanUpdate(bool faultMode, const DateTime& nowLocal, bool timeValid);
