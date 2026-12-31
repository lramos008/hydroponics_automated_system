@echo off
rem Doble clic: carga la red en el ESP32 y levanta broker, simulador y dashboard.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0configurar_wifi.ps1"
pause
