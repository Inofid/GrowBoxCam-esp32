#include "camera.h"
#include "config.h"
#include "settings.h"
#include "rtc.h"
#include "light.h"

#include <esp_camera.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

struct UploadJob {
  uint8_t* data;
  size_t   len;
  bool     manual;
};

static bool camOk = false;
static bool uploadStarted = false;
static volatile bool captureRequested = false;
static uint32_t nextCaptureEpoch = 0;
static QueueHandle_t uploadQueue = nullptr;

// Диагностика последнего снимка для веб-панели
static volatile bool     lastShotDone = false;   // был ли уже снимок
static volatile uint32_t lastShotMs = 0;         // millis() последнего снимка
static volatile uint32_t lastShotSize = 0;       // размер JPEG, байт
static volatile int16_t  lastHttpCode = -999;    // ответ сервера (-999 — ещё не отправлялся)
static volatile uint8_t  lastError = 0;          // 0 — ок, см. CameraDiag::error
static volatile bool     lastManual = false;     // снимок по кнопке
static volatile uint8_t  recoverCount = 0;       // сколько раз переинициализировали камеру
static volatile uint16_t lastGrabMs = 0;         // сколько мс заняло получение кадра
static volatile bool     streamActive = false;   // идёт MJPEG-поток (предпросмотр)
static bool shotPending = false;                 // снимок ждёт, пока подсветка выйдет на 100 %
static bool shotPendingScheduled = false;        // отложенный снимок — по расписанию
static bool shotPendingManual = false;           // отложенный снимок — по кнопке

bool cameraOk() {
  return camOk;
}

CameraDiag cameraDiag() {
  CameraDiag d = {};
  d.ageSec = 0xFFFFFFFFUL;
  d.size = lastShotSize;
  d.httpCode = lastHttpCode;
  d.error = lastError;
  d.manual = lastManual;
  d.recoveries = recoverCount;
  d.grabMs = lastGrabMs;
  sensor_t* s = esp_camera_sensor_get();
  d.sensorPid = s ? (uint8_t)s->id.PID : 0;
  if (lastShotDone) d.ageSec = (uint32_t)(millis() - lastShotMs) / 1000UL;
  return d;
}

void cameraRequestSnapshot() {
  captureRequested = true;
}

// Задача выгрузки: кадр уже скопирован в PSRAM, камера свободна.
// HTTP-обмен идёт здесь и не задерживает основной цикл управления.
static void uploadTask(void*) {
  UploadJob job;
  for (;;) {
    if (xQueueReceive(uploadQueue, &job, portMAX_DELAY) != pdTRUE) continue;

    if (WiFi.status() == WL_CONNECTED) {
      HTTPClient http;
      http.setConnectTimeout(HTTP_CONNECT_TIMEOUT_MS);
      http.setTimeout(HTTP_READ_TIMEOUT_MS);
      if (http.begin(SERVER_URL)) {
        http.addHeader("Content-Type", "image/jpeg");
        int code = http.POST(job.data, job.len);
        lastHttpCode = (int16_t)code;
        Serial.printf("POST %d, %u bytes%s\n", code, (unsigned)job.len, job.manual ? " (manual)" : "");
        http.end();
      } else {
        lastError = 5;
        Serial.println("POST: не удалось начать запрос");
      }
    } else {
      lastError = 4;
      Serial.printf("POST: нет Wi-Fi, кадр %u байт отброшен\n", (unsigned)job.len);
    }

    free(job.data);
  }
}

static void uploadStart() {
  if (uploadStarted) return;
  uploadQueue = xQueueCreate(UPLOAD_QUEUE_LEN, sizeof(UploadJob));
  if (!uploadQueue) {
    Serial.println("UPLOAD: не удалось создать очередь");
    return;
  }
  xTaskCreatePinnedToCore(uploadTask, "upload", 8192, nullptr, 1, nullptr, 0);
  uploadStarted = true;
}

// Прогрев сенсора: OV2640 обновляет AWB/AGC по кадрам, поэтому первые кадры
// после инициализации выходят с зелёным оттенком. Отбрасываем их.
static void cameraWarmup(uint8_t frames) {
  for (uint8_t i = 0; i < frames; i++) {
    camera_fb_t* f = esp_camera_fb_get();
    if (f) esp_camera_fb_return(f);
    delay(60);
  }
}

// Запуск сенсора камеры (используется при старте и при восстановлении).
static bool cameraSensorStart() {
  camera_config_t config = {};
  // Камера тоже использует LEDC для XCLK: уводим её на канал 7 / таймер 3,
  // чтобы не переконфигурировать ШИМ подсветки/насоса/кулера (каналы 0..2, таймеры 0..2).
  config.ledc_channel = LEDC_CHANNEL_7;
  config.ledc_timer   = LEDC_TIMER_3;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size   = FRAMESIZE_UXGA;
  config.jpeg_quality = 10;
  // Два буфера в PSRAM: пока один отдаётся, второй уже заполняется —
  // меньше «пустых» кадров (esp_camera_fb_get() == nullptr) при съёмке.
  config.fb_count     = 2;
  config.grab_mode    = CAMERA_GRAB_LATEST;

  if (esp_camera_init(&config) != ESP_OK) return false;

  // Явно включаем автоматы сенсора и прогреваем AWB/AGC: без этого первые кадры
  // после инициализации выходят с зелёным оттенком.
  sensor_t* s = esp_camera_sensor_get();
  if (s) {
    s->set_whitebal(s, 1);       // AWB
    s->set_awb_gain(s, 1);
    s->set_wb_mode(s, 0);        // авто
    s->set_exposure_ctrl(s, 1);
    s->set_gain_ctrl(s, 1);
    s->set_saturation(s, 0);
  }
  cameraWarmup(3);
  return true;
}

// Восстановление камеры, если сенсор перестал отдавать кадры (сбой питания/шлейфа).
// camOk намеренно не меняем: если восстановление не удалось, попробуем ещё раз
// при следующем снимке (иначе cameraUpdate() перестанет вызываться до перезагрузки).
static bool cameraRecover() {
  Serial.println("Камера: переинициализация...");
  recoverCount = (uint8_t)(recoverCount + 1);
  esp_camera_deinit();
  delay(50);
  return cameraSensorStart();
}

void cameraInit() {
  camOk = cameraSensorStart();
  if (!camOk) Serial.println("Камера: ошибка инициализации");

  // Первичная привязка точки съёмки к минутной сетке
  DateTime now;
  if (rtcNow(now)) {
    uint32_t interval = (uint32_t)settingsGet().captureIntervalMin * 60UL;
    if (interval == 0) interval = 60UL;
    uint32_t nowEpoch = now.unixtime();
    nextCaptureEpoch = (nowEpoch / interval) * interval + interval;
  }

  uploadStart();
}

bool cameraStreamActive() {
  return streamActive;
}

// Режим предпросмотра: для потока нужно меньшее разрешение и мягче качество,
// чтобы кадры успевали уходить по Wi-Fi. После остановки возвращаем UXGA/10.
void cameraStreamMode(bool on) {
  if (streamActive == on) return;
  streamActive = on;
  if (!camOk) return;
  sensor_t* s = esp_camera_sensor_get();
  if (s) {
    s->set_framesize(s, on ? FRAMESIZE_VGA : FRAMESIZE_UXGA);
    s->set_quality(s, on ? 12 : 10);
  }
  // Сенсору нужно перестроиться после смены разрешения — отбрасываем кадры
  cameraWarmup(2);
}

void cameraUpdate(bool faultMode, const DateTime& nowLocal, bool timeValid) {
  if (faultMode || !timeValid || !camOk || streamActive) {
    // Снимок откладывали ради подсветки, но условия изменились (авария, видео,
    // сбой часов) — отменяем вспышку и возвращаем свет к обычному уровню.
    if (shotPending) {
      shotPending = false;
      lightShotBoostEnd();
    }
    return;
  }

  Settings s = settingsGet();

  int mins = timeToMinutes(nowLocal.hour(), nowLocal.minute());
  bool daylightWindow = (mins >= s.dawnEndHour * 60 && mins < s.duskStartHour * 60);
  uint32_t nowEpoch = nowLocal.unixtime();

  uint32_t intervalSec = (uint32_t)s.captureIntervalMin * 60UL;
  if (intervalSec == 0) intervalSec = 60UL;  // защита от мусора в настройках

  // Точка следующего снимка не должна отставать/убегать от текущего времени больше
  // чем на один интервал. Ночью (вне daylightWindow) nextCaptureEpoch не обновляется,
  // а после простоя, смены интервала или коррекции времени по NTP разница достигает
  // часов. Без этой поправки условие nowEpoch >= nextCaptureEpoch истинно на каждом
  // проходе loop() и в первые секунды уходит пачка снимков, пока точка не догонит время.
  int32_t captureDrift = (int32_t)(nowEpoch - nextCaptureEpoch);
  if (captureDrift > (int32_t)intervalSec || captureDrift < -(int32_t)intervalSec) {
    nextCaptureEpoch = nowEpoch;  // снимаем один раз сейчас, дальше — по интервалу
  }

  bool doScheduled = daylightWindow && (int32_t)(nowEpoch - nextCaptureEpoch) >= 0;
  if (doScheduled) nextCaptureEpoch += intervalSec;

  bool newManual = captureRequested;
  if (newManual) captureRequested = false;

  if (!doScheduled && !newManual && !shotPending) return;

  // Вспышка подсветки (галочка «Подсветить снимки»): плавно поднимаем лампу
  // до 100 %, снимаем и плавно возвращаем к прежнему уровню. Если уже 100 % —
  // вспышки нет, снимаем сразу. Галочка снята — снимок без вспышки, как раньше.
  if (shotPending) {
    if (!lightShotBoostReady()) {
      if (newManual) captureRequested = true;  // не теряем повторное нажатие кнопки
      return;                                  // подсветка ещё поднимается
    }
    lightShotBoostEnd();                       // снимаем сейчас → запускаем возврат
    doScheduled = shotPendingScheduled;
    newManual = shotPendingManual;
    shotPending = false;
  } else if (s.shotLightBoost) {
    lightShotBoostStart();
    if (!lightShotBoostReady()) {
      shotPending = true;
      shotPendingScheduled = doScheduled;
      shotPendingManual = newManual;
      return;
    }
  }
  bool doManual = newManual;

  if (!uploadQueue) {
    lastError = 6;
    lastShotDone = true;
    lastShotMs = millis();
    lastShotSize = 0;
    lastHttpCode = -999;
    lastManual = doManual;
    Serial.println("UPLOAD: очередь недоступна, кадр отброшен");
    return;
  }

  // esp_camera_fb_get() не ждёт кадр: после простоя очередь может быть пуста,
  // поэтому сначала несколько попыток, и только потом переинициализация камеры.
  uint32_t grabStartMs = millis();
  camera_fb_t* fb = nullptr;
  for (uint8_t i = 0; i < 5 && !fb; i++) {
    fb = esp_camera_fb_get();
    if (!fb) delay(80);
  }
  if (!fb && cameraRecover()) fb = esp_camera_fb_get();
  lastGrabMs = (uint16_t)(millis() - grabStartMs);
  if (!fb) {
    lastError = 1;
    lastShotDone = true;
    lastShotMs = millis();
    lastShotSize = 0;
    lastHttpCode = -999;
    lastManual = doManual;
    Serial.println("Камера: кадр не получен");
    return;
  }

  UploadJob job = {};
  job.len = fb->len;
  job.manual = doManual;
  job.data = (uint8_t*)ps_malloc(fb->len);
  if (!job.data) job.data = (uint8_t*)malloc(fb->len);  // резерв, если PSRAM недоступна
  if (job.data) memcpy(job.data, fb->buf, fb->len);
  esp_camera_fb_return(fb);

  if (!job.data) {
    lastError = 2;
    lastShotDone = true;
    lastShotMs = millis();
    lastShotSize = 0;
    lastHttpCode = -999;
    lastManual = doManual;
    Serial.println("Кадр: не хватило памяти");
    return;
  }

  // Кадр готов к отправке — фиксируем для веб-панели (код ответа появится позже)
  lastError = 0;
  lastHttpCode = -999;
  lastShotSize = job.len;
  lastManual = doManual;
  lastShotMs = millis();
  lastShotDone = true;

  if (xQueueSend(uploadQueue, &job, 0) != pdTRUE) {
    lastError = 3;
    lastShotSize = 0;
    Serial.printf("UPLOAD: очередь заполнена, кадр %u байт отброшен\n", (unsigned)job.len);
    free(job.data);
  }
}
