GrowBoxCam — сборка в Arduino IDE
=================================

1. Boards Manager: установите "esp32 by Espressif Systems" версии 3.3.12.
2. Library Manager:
     RTClib (Adafruit)            2.1.4
     Adafruit ADS1X15             2.5.0+  (Adafruit BusIO подтянется сам)
3. Tools для платы "AI Thinker ESP32-CAM":
     Flash Mode        : DIO
     Flash Size        : 4 MB
     Partition Scheme  : Minimal SPIFFS (1.9MB APP with OTA / 128KB SPIFFS)
     PSRAM             : Enabled
     Upload Speed      : 460800
4. Настройки (Wi-Fi, адрес сервера, OTA) впишите прямо в GrowBoxCam.ino —
   он открывается первым, создавать никаких файлов не нужно.
   (secrets.h — вариант для PlatformIO; если файл есть, он имеет приоритет.)
5. Прошивка: вставьте плату в штатный USB-модуль (ESP32-CAM-MB из комплекта),
   подключите USB-кабель, выберите COM-порт и нажмите "Загрузить".
   Перемычки не нужны. Без модуля: USB-TTL адаптер + GPIO0 -> GND при старте.
   Далее доступно OTA: сетевой порт "growbox-cam" (mDNS),
   пароль — если задан OTA_PASSWORD.

Подробности и схема подключения — README.md в корне репозитория.

Лицензии: код — MIT (LICENSE), аппаратная часть и 3D-модели — CC BY 4.0
(LICENSE-HARDWARE.md). Полные тексты — в корне репозитория.
