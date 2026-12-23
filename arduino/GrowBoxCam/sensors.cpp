#include "sensors.h"
#include "config.h"
#include "settings.h"

#include <Wire.h>
#include <Adafruit_ADS1X15.h>

SensorData sens;
bool adsOk = false;
bool waterEmpty = false;

static Adafruit_ADS1115 ads;

// Медианный фильтр канала почвы: капля воды/палец дают короткие выбросы,
// медиана по последним SOIL_MEDIAN_SIZE отсчётам их отбрасывает.
static float soilWindow[SOIL_MEDIAN_SIZE];
static uint8_t soilWindowCount = 0;
static uint8_t soilWindowPos = 0;

static float soilMedian() {
  float tmp[SOIL_MEDIAN_SIZE];
  uint8_t n = soilWindowCount;
  for (uint8_t i = 0; i < n; i++) tmp[i] = soilWindow[i];
  for (uint8_t i = 1; i < n; i++) {   // сортировка вставками (n <= 7)
    float v = tmp[i];
    int8_t j = (int8_t)i - 1;
    while (j >= 0 && tmp[j] > v) {
      tmp[j + 1] = tmp[j];
      j--;
    }
    tmp[j + 1] = v;
  }
  return tmp[n / 2];
}

void i2cBusInit() {
  Wire.begin(I2C_SDA, I2C_SCL);
  Wire.setTimeOut(I2C_TIMEOUT_MS);
}

static uint8_t i2cProbe(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission();
}

void sensorsInit() {
  i2cBusInit();
  if (ads.begin(ADS_ADDR, &Wire)) {
    ads.setGain(GAIN_ONE);
    adsOk = true;
  } else {
    adsOk = false;
    Serial.println("ADS1115: не найден");
  }
}

static bool readAdsSafely() {
  if (!adsOk) return false;

  uint8_t err = i2cProbe(ADS_ADDR);
  if (err != 0) {
    Serial.printf("ADS1115 I2C error: %u\n", err);
    adsOk = false;
    i2cBusInit();
    return false;
  }

  sens.waterRaw = ads.readADC_SingleEnded(0);
  sens.lightRaw = ads.readADC_SingleEnded(1);
  float battRaw = ads.readADC_SingleEnded(2);

  sens.soilRawInstant = ads.readADC_SingleEnded(3);
  soilWindow[soilWindowPos] = sens.soilRawInstant;
  soilWindowPos = (uint8_t)((soilWindowPos + 1) % SOIL_MEDIAN_SIZE);
  if (soilWindowCount < SOIL_MEDIAN_SIZE) soilWindowCount++;
  sens.soilRaw = soilMedian();

  float soilPct = 100.0f * (1.0f - sens.soilRaw / ADC_MAX_RAW);
  if (soilPct < 0) soilPct = 0;
  if (soilPct > 100) soilPct = 100;
  sens.soilPercent = soilPct;

  sens.batteryVoltage = (battRaw / ADC_MAX_RAW) * 4.096f * 1.42f;
  return true;
}

void sensorsUpdate() {
  if (adsOk) readAdsSafely();
  waterEmpty = adsOk && (sens.waterRaw > settingsGet().waterTankThreshold);
}

void sensorsRecover() {
  if (i2cProbe(ADS_ADDR) == 0) {
    Serial.println("ADS1115: восстановление...");
    ads.begin(ADS_ADDR);
    ads.setGain(GAIN_ONE);
    adsOk = true;
  }
}
