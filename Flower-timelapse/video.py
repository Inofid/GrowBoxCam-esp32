#!/usr/bin/env python3
"""Склейка кадров из captures/ в lossless-видео video/output_lossless.mp4.

Запуск:
    python video.py
    make_video.bat

Требуется moviepy (см. requirements.txt). Кадры должны быть одного разрешения.
Пути считаются относительно этого файла, поэтому запускать можно из любого каталога.
"""

import os
from glob import glob

try:  # moviepy >= 2.0
    from moviepy import ImageSequenceClip
except ImportError:  # moviepy 1.x
    from moviepy.video.io.ImageSequenceClip import ImageSequenceClip

BASE_DIR = os.path.dirname(os.path.abspath(__file__))
IMAGE_FOLDER = os.path.join(BASE_DIR, "captures")
VIDEO_FOLDER = os.path.join(BASE_DIR, "video")
OUTPUT_PATH = os.path.join(VIDEO_FOLDER, "output_lossless.mp4")

image_files = []
for ext in ("*.jpg", "*.jpeg", "*.png"):
    image_files.extend(glob(os.path.join(IMAGE_FOLDER, ext)))

# Имена файлов вида img_2026-12-20_13-05-00.jpg сортируются = хронологический порядок
image_files = sorted(image_files)

if not image_files:
    print(f"В папке '{IMAGE_FOLDER}' не найдено картинок!")
    raise SystemExit(1)

print(f"Найдено картинок для склейки: {len(image_files)}")

# Папка video/ создаётся автоматически (в ней же лежит пример time_lapse.mp4)
os.makedirs(VIDEO_FOLDER, exist_ok=True)

fps = 30  # 1 кадр = 1/30 секунды
clip = ImageSequenceClip(image_files, fps=fps)

# crf=0 — без потери качества; libx264 воспроизводится везде
clip.write_videofile(
    OUTPUT_PATH,
    codec="libx264",
    preset="veryslow",
    ffmpeg_params=["-crf", "0"],
)

print(f"Видео создано: {OUTPUT_PATH}")

