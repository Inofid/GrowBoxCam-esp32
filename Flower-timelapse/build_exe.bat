@echo off
chcp 65001 >nul
setlocal
cd /d "%~dp0"

echo [1/2] Building FlowerTimeLapse (onedir) with PyInstaller...
python -m PyInstaller --noconfirm --clean --onedir --noconsole ^
    --name FlowerTimeLapse ^
    --icon "%~dp0app.ico" ^
    --version-file version_info.txt ^
    --exclude-module numpy ^
    --distpath "%~dp0." ^
    time_lapse.py
if errorlevel 1 (
    echo.
    echo BUILD FAILED.
    pause
    exit /b 1
)

echo.
echo [2/2] Done: "%~dp0FlowerTimeLapse\FlowerTimeLapse.exe"
echo Single process in Task Manager: Flower time-lapse server (port 8080)
pause

