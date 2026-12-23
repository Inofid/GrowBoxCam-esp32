#include "net.h"
#include "config.h"
#include "rtc.h"

#include <WiFi.h>

static uint32_t nextNtpSyncMs = 0;
static uint32_t lastWifiAttemptMs = 0;

void netInit() {
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_CONNECT_TIMEOUT_MS) {
    delay(500);
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("WiFi OK, IP: %s\n", WiFi.localIP().toString().c_str());
    nextNtpSyncMs = rtcSyncFromNtp()
                        ? millis() + NTP_SYNC_INTERVAL_DAYS * 86400000UL
                        : millis() + NTP_RETRY_MS;
  } else {
    Serial.println("WiFi: не подключён");
    nextNtpSyncMs = millis() + NTP_RETRY_MS;
  }
}

void netUpdate(uint32_t nowMs) {
  if (WiFi.status() != WL_CONNECTED && nowMs - lastWifiAttemptMs > WIFI_RETRY_MS) {
    lastWifiAttemptMs = nowMs;
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);
  }

  if (WiFi.status() == WL_CONNECTED && (int32_t)(nowMs - nextNtpSyncMs) >= 0) {
    nextNtpSyncMs = rtcSyncFromNtp()
                        ? nowMs + NTP_SYNC_INTERVAL_DAYS * 86400000UL
                        : nowMs + NTP_RETRY_MS;
  }
}

bool netConnected() {
  return WiFi.status() == WL_CONNECTED;
}
