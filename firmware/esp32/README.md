# Firmware del ESP32

Puente entre el STM32 y la PC. Protocolo en `docs/system_description/08_protocols.md`.
El STM32 se simula en la PC (`tools/stm32_simulado.py`) y habla con la placa por el mismo puerto COM que se usa para grabar.

Para ESP32-S3, el módulo elegido. Probado con ESP-IDF v6.1.1. La placa de control se diseñó con
una ESP32-C3 SuperMini: falta adaptar el hardware.

## Compilar y grabar

Desde "PowerShell ESP-IDF" (acceso directo del escritorio), en esta carpeta:

```powershell
idf.py build
```

```powershell
idf.py -p COM3 flash
```

Para hablar con el STM32 real: `idf.py menuconfig`, menú `HAS`, enlace "Por UART"
(UART1, TX 17 y RX 18). Hay una tercera opción con el simulador dentro de la placa.

## Probar sin WiFi (el simulador hace de puente)

Tres terminales, desde la raíz del repositorio:

```powershell
& "$env:ProgramFiles\mosquitto\mosquitto.exe" -c firmware\esp32\tools\mosquitto_usb.conf
```

```powershell
C:\Espressif\tools\python\v6.1.1\venv\Scripts\python.exe firmware\esp32\tools\stm32_simulado.py
```

```powershell
powershell -ExecutionPolicy Bypass -File software\dashboard\serve.ps1
```

Abrir <http://localhost:8765/dashboard.html?fuente=mqtt>. No usar el acceso directo
"HAS Hidroponia": arranca además su propio equipo simulado.

## Probar por WiFi

Poner la clave en `pass.txt` en el Escritorio (o nombre y clave en dos líneas) y correr,
sin el simulador ni otro broker abiertos:

```powershell
powershell -ExecutionPolicy Bypass -File firmware\esp32\tools\configurar_wifi.ps1
```

Carga la red en la placa, genera la clave del broker (en `local\`, fuera de git),
abre el dashboard y deja Mosquitto corriendo.

## Tests

| Qué | Cómo |
|---|---|
| Protocolo, puente y simulador en la PC (gcc) | `test\host\run.ps1`, después de compilar una vez |
| De punta a punta con la placa | `tools\prueba_integral.py`, con el broker y el simulador andando. Reiniciar el simulador antes |

Por WiFi: `prueba_integral.py --puerto-broker 1884` (puerto sin clave, solo desde esta PC).

## Consola USB

`wifi`, `broker`, `estado`, `usb on|off`, `cmd {json}`, `hora <epoch>`; `ayuda` los lista.
