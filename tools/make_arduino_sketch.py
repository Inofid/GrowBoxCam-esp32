#!/usr/bin/env python3
"""Генерирует папку-скетч Arduino IDE из исходников PlatformIO.

Единственный источник кода — src/ и include/. Скрипт копирует их в
arduino/GrowBoxCam/ (имя папки и .ino обязаны совпадать — требование IDE),
кладёт secrets.example.h и краткую инструкцию README.txt.

Секреты (include/secrets.h) копируются только с флагом --with-secrets:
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
// GrowBoxCam — контроллер гроубокса на ESP32-CAM (AI Thinker).
//
// Это точка входа Arduino IDE: весь код находится в .cpp/.h файлах этой папки.
// Папка сгенерирована из src/ и include/ — правьте исходники в корне репозитория,
// затем выполните: python tools/make_arduino_sketch.py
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
4. Скопируйте secrets.example.h в secrets.h и впишите свои Wi-Fi и адрес сервера.
   Файл secrets.h в git не попадает.
5. Прошивка по USB: нужен USB-TTL адаптер, GPIO0 -> GND при старте.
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
        print("secrets.h не создан: скопируйте secrets.example.h в secrets.h в папке скетча")

    print(f"Скетч обновлён: {DST} ({copied} файлов из src/)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
