#pragma once
#include <Arduino.h>
#include <RTClib.h>

bool cameraOk();

void cameraInit();               // инициализация камеры + запуск задачи выгрузки
void cameraRequestSnapshot();    // ручной снимок (вызывается из веб-задачи)
void cameraUpdate(bool faultMode, const DateTime& nowLocal, bool timeValid);

// Режим предпросмотра (MJPEG-поток): на время видео камера переключается на
// меньшее разрешение и мягче качество, а плановые/ручные снимки не делаются.
void cameraStreamMode(bool on);
bool cameraStreamActive();

// Диагностика последнего снимка (показывается в веб-панели).
// ageSec = 0xFFFFFFFF, если снимков ещё не было.
struct CameraDiag {
  uint32_t ageSec;    // сколько секунд назад был последний снимок
  uint32_t size;      // размер JPEG, байт
  int16_t  httpCode;  // ответ сервера: -999 — ещё не отправлялся, -1 — ошибка соединения
  uint8_t  error;     // 0 — ок; 1 — кадр не получен; 2 — нет памяти; 3 — очередь заполнена;
                      // 4 — нет Wi-Fi; 5 — POST не начат; 6 — очередь не создана
  uint8_t  sensorPid; // PID сенсора (0x26 — OV2640), 0 — сенсор не отвечает
  uint8_t  recoveries;// сколько раз камера переинициализировалась
  uint16_t grabMs;    // сколько мс заняло получение кадра (выше — камера тормозила)
  bool     manual;    // снимок сделан по кнопке
};
CameraDiag cameraDiag();
