#pragma once
// Шаблон личных настроек.
//
// PlatformIO:  скопируйте этот файл в include/secrets.h
// Arduino IDE: скопируйте этот файл в папку скетча под именем secrets.h
//
// Файл secrets.h добавлен в .gitignore и в репозиторий не попадает.

#define WIFI_SSID    "your-wifi-ssid"
#define WIFI_PASS    "your-wifi-password"

// Приёмник JPEG: HTTP POST, Content-Type: image/jpeg, тело — кадр целиком
#define SERVER_URL   "http://192.168.1.10:8080/upload"

// OTA: устройство будет доступно как <OTA_HOSTNAME>.local (порт 3232)
#define OTA_HOSTNAME "growbox-cam"
#define OTA_PASSWORD ""            // пусто = OTA без пароля
