@echo off
rem Запуск сервера вручную: если собран exe — запускаем его, иначе pythonw + скрипт.
cd /d "%~dp0"
if exist "%~dp0FlowerTimeLapse\FlowerTimeLapse.exe" (
    start "" "%~dp0FlowerTimeLapse\FlowerTimeLapse.exe"
    exit /b 0
)
if exist "%~dp0FlowerTimeLapse.exe" (
    start "" "%~dp0FlowerTimeLapse.exe"
    exit /b 0
)
if exist "%~dp0dist\FlowerTimeLapse.exe" (
    start "" "%~dp0dist\FlowerTimeLapse.exe"
    exit /b 0
)
start "" pythonw "%~dp0time_lapse.py"

