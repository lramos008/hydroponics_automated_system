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

## Avisos al celular (Telegram)

1. En Telegram, hablar con `@BotFather`, mandar `/newbot` y seguir los pasos.
2. Abrir el bot creado y mandarle cualquier mensaje.
3. Con el simulador cerrado, doble clic en `tools\Conectar Telegram.cmd` y pegar la clave del bot.

Llega un mensaje de prueba. La clave queda guardada en la placa (sin cifrar). `telegram off` en la consola lo desactiva.

## Dashboard en el celular

Con el WiFi ya configurado, doble clic en `tools\Dashboard en el celular.cmd`. La primera vez pide una
clave; después muestra la dirección para abrir en el celular, que tiene que estar en la misma red.

## Registros de la SD

En el dashboard, la tarjeta "Registros" trae los últimos días o un período y los guarda en CSV.
El STM32 simulado inventa los registros de los últimos 30 días.

## Actualizar el STM32

En el dashboard, "Actualización del equipo" ofrece la versión del paquete (`software/dashboard/js/paquete.js`) si es más nueva. El paquete se arma con `python tools/armar_paquete.py <versión> "<novedades>" [firmware.bin]`; sin `.bin` sale uno de prueba. Para instalar un archivo suelto, agregar `?tecnico` a la dirección. El protocolo está en [08_protocols.md](../../docs/system_description/08_protocols.md).

- Con `HAS_LINK_UART`: BOOT0 en GPIO4 y NRST en GPIO5 (se cambian en `menuconfig`).
- Con el simulador (`HAS_LINK_USB`), `tools/stm32_simulado.py` imita el bootloader. `python tools/firmware_de_prueba.py` genera `local/prueba_stm32.bin`, y con `--fallar-grabacion` la primera grabación se corta a la mitad.
- La partición `stm32fw` (`partitions.csv`) guarda el archivo recibido. Al pasar a esta tabla la red guardada se conserva.

## Tests

| Qué | Cómo |
|---|---|
| Protocolo, puente y simulador en la PC (gcc) | `test\host\run.ps1`, después de compilar una vez |
| De punta a punta con la placa | `tools\prueba_integral.py`, con el broker y el simulador andando. Reiniciar el simulador antes |

Por WiFi: `prueba_integral.py --puerto-broker 1884` (puerto sin clave, solo desde esta PC).

## Consola USB

`wifi`, `broker`, `telegram`, `aviso`, `estado`, `usb on|off`, `cmd {json}`, `hora <epoch>`; `ayuda` los lista.
