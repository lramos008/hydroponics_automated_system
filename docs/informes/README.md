# Informes de pruebas: ESP32-S3, comunicación y dashboard

Pruebas hechas el 30 y 31 de diciembre de 2026 sobre el firmware de `firmware/esp32/`.

| Informe | Qué se probó | Resultado |
|---|---|---|
| [1. PC y USB](01_pc_y_usb.md) | Protocolo, puente y dashboard sin WiFi | Sin fallas |
| [2. WiFi](02_wifi.md) | Puesta en marcha y prueba de punta a punta | Dos problemas encontrados y corregidos |
| [3. Cortes y reinicios](03_cortes_y_reinicios.md) | Caída del broker, del STM32 y reinicio del ESP32 | Se recupera solo |
| [4. Prueba larga](04_prueba_larga.md) | 2 horas de funcionamiento, con y sin ahorro de energía | Funciona, con cortes esporádicos |
| [5. Alarmas durante un corte](05_alarmas_durante_un_corte.md) | Alarmas y eventos sin conexión | Llegan al reconectar |
| [6. Avisos y celular](06_avisos_y_celular.md) | Avisos por Telegram y dashboard en el celular | Funcionan en el teléfono |
| [7. Registros](07_registros.md) | Descarga de registros desde el dashboard | Funciona con registros simulados |
| [8. Actualización del STM32](08_actualizacion.md) | Grabar el STM32 desde el dashboard | Funciona con el bootloader simulado |

## Montaje común

```
PC (STM32 simulado) ──USB/COM3──> ESP32-S3 ──WiFi/MQTT──> Mosquitto (PC) ──WebSockets──> dashboard
```

- Placa: ESP32-S3 SuperMini. ESP-IDF v6.1.1.
- PC con Windows 11, Mosquitto y el dashboard de `software/dashboard/`.
- El STM32 se simula con un programa en la PC (`firmware/esp32/tools/stm32_simulado.py`), que usa el mismo formato de línea del [protocolo](../system_description/08_protocols.md).

## Alcance

Lo que **no** se probó, y conviene aclarar en el trabajo:

- El STM32 real: todas las mediciones y fallas son simuladas.
- La UART por los pines del ESP32 (GPIO17 y 18): las líneas viajaron por el USB.
- La placa de control, diseñada para una ESP32-C3 SuperMini.
- Funcionamiento durante días o semanas.

## Archivos

- `registros/`: salida original de las pruebas 4 y 5.
- `scripts/`: programas usados en las pruebas 4 y 5, tal como se corrieron. `prueba_larga.py` recibe los minutos y la ruta de `stm32_simulado.py`; `prueba_corte.py` recibe la configuración de Mosquitto y el número de proceso del broker, al que cierra. Los dos usan COM3 y el puerto 1884 del broker.

Las pruebas 1 a 3 no tienen registro guardado: sus informes se escribieron a partir del historial de la sesión de trabajo.
