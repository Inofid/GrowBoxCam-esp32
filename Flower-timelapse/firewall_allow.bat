@echo off
rem Разрешает входящие подключения к серверу таймлапса (TCP 8080) в брандмауэре Windows.
rem Нужны права администратора: появится запрос UAC.
chcp 65001 >nul
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0autostart.ps1" -Action firewall
echo.
pause
