"""HTTP-сервер таймлапса: принимает JPEG от камеры, переворачивает на 180 и сохраняет в captures/.

Запуск:
    python time_lapse.py        — с окном консоли
    pythonw time_lapse.py       — без окна консоли
    dist\\FlowerTimeLapse.exe    — собранный exe (см. build_exe.bat)

Настройки через переменные окружения:
    TIME_LAPSE_PORT — порт сервера (по умолчанию 8080)
"""

import datetime
import faulthandler
import io
import os
import sys
import traceback
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

from PIL import Image

# Пути считаем от папки скрипта/собранного exe, чтобы сервер работал
# из любого рабочего каталога (важно для Планировщика заданий).
if getattr(sys, "frozen", False):  # запущены как exe, собранный PyInstaller
    _exe_dir = os.path.dirname(sys.executable)
    # Сборка --onedir: рядом с exe лежит папка _internal, а данные (captures, лог)
    # должны оставаться в корне проекта, поэтому поднимаемся на уровень выше.
    if os.path.isdir(os.path.join(_exe_dir, "_internal")):
        BASE_DIR = os.path.dirname(_exe_dir)
    else:
        BASE_DIR = _exe_dir
else:
    BASE_DIR = os.path.dirname(os.path.abspath(__file__))

SAVE_DIR = os.path.join(BASE_DIR, "captures")
LOG_PATH = os.path.join(BASE_DIR, "time_lapse.log")
PORT = int(os.environ.get("TIME_LAPSE_PORT", "8080"))
MAX_LOG_BYTES = 2 * 1024 * 1024  # лог ротируется, чтобы не расти бесконечно


class Tee:
    """Пишет одновременно в консоль (если она есть) и в файл лога."""

    def __init__(self, *streams):
        self._streams = [s for s in streams if s is not None]

    def write(self, data):
        for stream in self._streams:
            try:
                stream.write(data)
                stream.flush()
            except Exception:
                pass
        return len(data)

    def flush(self):
        for stream in self._streams:
            try:
                stream.flush()
            except Exception:
                pass


def setup_logging():
    """Перенаправляет stdout/stderr в time_lapse.log (простая ротация)."""
    try:
        if os.path.exists(LOG_PATH) and os.path.getsize(LOG_PATH) > MAX_LOG_BYTES:
            os.replace(LOG_PATH, LOG_PATH + ".old")
    except OSError:
        pass
    log_file = open(LOG_PATH, "a", encoding="utf-8", buffering=1)
    sys.stdout = Tee(sys.stdout, log_file)
    sys.stderr = Tee(sys.stderr, log_file)
    # Падения на уровне C (переполнение стека и т.п.) тоже попадут в лог
    try:
        faulthandler.enable(log_file)
    except Exception:
        pass
    return log_file


def install_excepthook():
    """Необработанные исключения пишем в лог: в режиме без консоли они иначе теряются."""

    def handle(exc_type, exc_value, exc_tb):
        log("НЕОБРАБОТАННАЯ ОШИБКА:\n" + "".join(traceback.format_exception(exc_type, exc_value, exc_tb)))

    sys.excepthook = handle


def log(message):
    print(f"{datetime.datetime.now():%Y-%m-%d %H:%M:%S} {message}", flush=True)


def next_image_path():
    """Путь для нового кадра: img_ГГГГ-ММ-ДД_ЧЧ-ММ-СС.jpg (суффикс при совпадении секунды)."""
    stamp = datetime.datetime.now().strftime("%Y-%m-%d_%H-%M-%S")
    path = os.path.join(SAVE_DIR, f"img_{stamp}.jpg")
    counter = 1
    while os.path.exists(path):
        path = os.path.join(SAVE_DIR, f"img_{stamp}_{counter}.jpg")
        counter += 1
    return path


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        try:
            length = int(self.headers.get("Content-Length", 0))
            data = self.rfile.read(length)

            # Переворачиваем изображение на 180 градусов
            try:
                img = Image.open(io.BytesIO(data))
                img = img.transpose(Image.ROTATE_180)
                buf = io.BytesIO()
                img.save(buf, format="JPEG")
                data = buf.getvalue()
            except Exception as e:
                log(f"Не удалось перевернуть изображение: {e}")

            path = next_image_path()
            with open(path, "wb") as f:
                f.write(data)
            log(f"Сохранено {os.path.basename(path)} ({len(data)} байт)")

            self.send_response(200)
            self.end_headers()
            self.wfile.write(b"OK")
        except Exception as e:
            log(f"Ошибка обработки запроса: {e}")
            try:
                self.send_response(500)
                self.end_headers()
                self.wfile.write(b"ERROR")
            except Exception:
                pass

    def do_GET(self):
        # Проверка «сервер жив»: http://localhost:8080/
        try:
            frames = len([n for n in os.listdir(SAVE_DIR) if n.lower().endswith(".jpg")])
        except OSError:
            frames = 0
        body = f"TimeLapse server is running. Frames: {frames}\n".encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass  # тише в логе: не пишем каждый запрос


def main():
    exit_code = 0
    log_file = None
    # Лог может не открыться (нет прав, отключён диск) — сервер всё равно должен работать
    try:
        log_file = setup_logging()
        install_excepthook()
    except OSError as e:
        print(f"Не удалось открыть {LOG_PATH}: {e}", file=sys.__stderr__ or sys.stdout)

    try:
        os.makedirs(SAVE_DIR, exist_ok=True)
        log("=" * 70)
        log(f"Запуск сервера. Каталог: {BASE_DIR}")

        try:
            server = ThreadingHTTPServer(("0.0.0.0", PORT), Handler)
        except OSError as e:
            log(f"Не удалось занять порт {PORT}: {e}")
            log("Скорее всего, сервер уже запущен. Второй экземпляр не нужен.")
            exit_code = 1
            return exit_code

        log(f"Сервер слушает 0.0.0.0:{PORT}, кадры пишутся в {SAVE_DIR}")
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            log("Остановка по Ctrl+C")
        finally:
            server.server_close()
        return exit_code
    except Exception:
        log("КРИТИЧЕСКАЯ ОШИБКА:\n" + traceback.format_exc())
        exit_code = 1
        return exit_code
    finally:
        log(f"Процесс завершается, код {exit_code}")
        if log_file:
            try:
                log_file.close()
            except Exception:
                pass


if __name__ == "__main__":
    sys.exit(main())
