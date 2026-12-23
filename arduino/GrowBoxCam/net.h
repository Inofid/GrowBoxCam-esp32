#pragma once
#include <Arduino.h>

void netInit();                    // подключение к Wi-Fi + первичная синхронизация времени
void netUpdate(uint32_t nowMs);    // переподключение и периодическая синхронизация NTP
bool netConnected();
