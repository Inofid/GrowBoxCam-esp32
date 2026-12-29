#!/usr/bin/env python3
"""Генерирует папку-скетч Arduino IDE из исходников PlatformIO.

Единственный источник кода — src/ и include/. Скрипт копирует их в
arduino/GrowBoxCam/ (имя папки и .ino обязаны совпадать — требование IDE),
кладёт secrets.example.h и краткую инструкцию README.txt.

Настройки для Arduino IDE (Wi-Fi, адрес сервера, OTA) пользователь вписывает
прямо в GrowBoxCam.ino — создавать secrets.h не нужно. Для PlatformIO (и при
желании для Arduino) можно положить include/secrets.h: он имеет приоритет.

Секреты (include/secrets.h) копируются в скетч только с флагом --with-secrets:
в публичный репозиторий они попадать не должны.

Запуск:
    python tools/make_arduino_sketch.py
    python tools/make_arduino_sketch.py --with-secrets
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "src"
INCLUDE = ROOT / "include"
DST = ROOT / "arduino" / "GrowBoxCam"
INO = DST / "GrowBoxCam.ino"

INO_TEXT = """\
// ============================================================================
//  GrowBoxCam — контроллер гроубокса на ESP32-CAM (AI Thinker)
// ============================================================================
//  Этот файл — точка входа Arduino IDE. Здесь только НАСТРОЙКИ, весь код
//  лежит в файлах .cpp/.h рядом (папка сгенерирована из src/ и include/).
//
//  ── 1. Wi-Fi ───────────────────────────────────────────────────────────────
//  Имя и пароль домашней сети (сеть должна быть 2.4 ГГц):
#define WIFI_SSID    "your-wifi-ssid"
#define WIFI_PASS    "your-wifi-password"
//
//  ── 2. Компьютер с сервером таймлапса (папка Flower-timelapse) ─────────────
//  IP компьютера в вашей сети и порт 8080. Если съёмка не нужна — не трогайте:
#define SERVER_URL   "http://192.168.1.10:8080/upload"
//
//  ── 3. Обновление прошивки по Wi-Fi (OTA) ──────────────────────────────────
//  Сетевое имя платы: <OTA_HOSTNAME>.local. Пароль можно оставить пустым:
#define OTA_HOSTNAME "growbox-cam"
#define OTA_PASSWORD ""
//
//  ── 4. Настройки Arduino IDE (меню «Инструменты») ─────────────────────────
//  Board            : AI Thinker ESP32-CAM
//  Flash Mode       : DIO
//  Flash Size       : 4 MB (32 Mb)
//  Partition Scheme : Minimal SPIFFS (1.9MB APP with OTA)
//  PSRAM            : Enabled
//  Upload Speed     : 460800
//
//  ── 5. Прошивка ────────────────────────────────────────────────────────────
//  1) Вставьте ESP32-CAM в штатный USB-модуль (ESP32-CAM-MB из комплекта) —
//     перемычки не нужны, модуль сам переводит плату в режим загрузки.
//  2) Подключите USB-кабель, выберите COM-порт и нажмите «Загрузить».
//  3) Откройте Монитор порта (115200) — там будет IP-адрес платы.
//
//  Если модуля нет: USB-TTL адаптер, при загрузке замкнуть GPIO0 на GND,
//  после загрузки перемычку убрать и нажать Reset.
//
//  Подробная инструкция, схема подключения и настройки — README.md в корне
//  репозитория: https://github.com/Inofid/GrowBoxCam-esp32
// ============================================================================
"""

SKETCH_README = """\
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
"""


def main() -> int:
    parser = argparse.ArgumentParser(description="Генерация скетча Arduino IDE")
    parser.add_argument("--with-secrets", action="store_true",
                        help="скопировать include/secrets.h как secrets.h")
    args = parser.parse_args()

    if not SRC.is_dir():
        print(f"Не найдена папка исходников: {SRC}", file=sys.stderr)
        return 1

    DST.mkdir(parents=True, exist_ok=True)

    # Чистим только сгенерированные файлы; secrets.h пользователя не трогаем
    for path in DST.iterdir():
        if path.is_file() and path.suffix in {".cpp", ".h", ".ino", ".txt"} and path.name != "secrets.h":
            path.unlink()

    copied = 0
    for path in sorted(SRC.glob("*.cpp")) + sorted(SRC.glob("*.h")):
        # Читаем/пишем текстом и нормализуем переводы строк в LF,
        # чтобы содержимое совпадало при генерации на Windows и Linux (проверка в CI).
        text = path.read_text(encoding="utf-8-sig")
        (DST / path.name).write_text(text, encoding="utf-8", newline="\n")
        copied += 1

    INO.write_text(INO_TEXT, encoding="utf-8", newline="\n")
    (DST / "README.txt").write_text(SKETCH_README, encoding="utf-8", newline="\n")

    example = INCLUDE / "secrets.example.h"
    if example.exists():
        text = example.read_text(encoding="utf-8-sig")
        (DST / "secrets.example.h").write_text(text, encoding="utf-8", newline="\n")

    secrets = INCLUDE / "secrets.h"
    if args.with_secrets and secrets.exists():
        (DST / "secrets.h").write_text(secrets.read_text(encoding="utf-8-sig"),
                                       encoding="utf-8", newline="\n")
        print("Секреты скопированы в secrets.h (не коммитить!)")
    elif not (DST / "secrets.h").exists():
        print("Настройки для Arduino IDE — в GrowBoxCam.ino (secrets.h не обязателен)")

    print(f"Скетч обновлён: {DST} ({copied} файлов из src/)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
