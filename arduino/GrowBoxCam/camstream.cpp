#include "camstream.h"
#include "config.h"
#include "camera.h"

#include <WiFi.h>
#include <WebServer.h>
#include <esp_camera.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Отдельный сервер на своём порту: основной WebUI (порт 80) остаётся отзывчивым,
// пока крутится поток.
static WebServer streamServer(STREAM_PORT);

// Заголовки и кадры multipart-потока пишем напрямую в сокет: у бесконечного
// потока нет Content-Length, поэтому WebServer::send() (он его добавляет) не подходит.
static void handleStream() {
  if (!cameraOk()) {
    streamServer.send(503, "text/plain", "Камера недоступна");
    return;
  }

  WiFiClient client = streamServer.client();
  client.setNoDelay(true);
  client.print("HTTP/1.1 200 OK\r\n"
               "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n"
               "Cache-Control: no-cache\r\n"
               "Connection: close\r\n\r\n");

  cameraStreamMode(true);  // VGA вместо UXGA — поток легче для Wi-Fi
  uint32_t startedMs = millis();

  while (client.connected() && (millis() - startedMs) < STREAM_MAX_DURATION_MS) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) {
      vTaskDelay(pdMS_TO_TICKS(20));
      continue;
    }

    char head[80];
    int headLen = snprintf(head, sizeof(head),
                           "--frame\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                           (unsigned)fb->len);

    bool ok = client.write((const uint8_t*)head, (size_t)headLen) == (size_t)headLen;
    if (ok) ok = client.write(fb->buf, fb->len) == fb->len;
    if (ok) ok = client.write((const uint8_t*)"\r\n", 2) == (size_t)2;
    esp_camera_fb_return(fb);

    if (!ok) break;  // клиент отключился или ошибка сети
    vTaskDelay(pdMS_TO_TICKS(STREAM_FRAME_DELAY_MS));
  }

  // Страницу закрыли или нажали «Стоп видео» — возвращаем снимкам UXGA
  cameraStreamMode(false);
  client.stop();
}

static void camStreamTask(void*) {
  streamServer.on("/stream", handleStream);
  streamServer.begin();
  for (;;) {
    streamServer.handleClient();
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void camStreamInit() {
  xTaskCreatePinnedToCore(camStreamTask, "camstream", 8192, nullptr, 1, nullptr, 0);
}
