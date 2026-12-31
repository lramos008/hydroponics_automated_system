# Arquitectura: reparto de tareas

Estado: **propuesta, a confirmar**.

| Parte | Qué hace | Qué guarda |
|---|---|---|
| STM32F401RE | Mide, decide y maneja las cargas; aplica protecciones; detecta fallas; atiende display y encoder | Perfil en uso, calibración, cuenta de dosis; registro en la SD |
| ESP32-S3 | Conecta por WiFi; hace de puente con la PC; manda los avisos al celular; entrega la hora al STM32 | Credenciales de WiFi y del servicio de avisos |
| PC (dashboard) | Muestra el estado; envía comandos y perfiles | Lista de perfiles |

Regla general: **solo el STM32 decide**. El ESP32 transporta y la PC pide.

## Datos que se intercambian

| De → a | Datos |
|---|---|
| STM32 → ESP32 → PC | Mediciones, estado de las cargas, modo, perfil en uso, dosis del día, calibración, alarmas y eventos |
| PC → ESP32 → STM32 | Cambio de modo, encender o apagar cargas, perfil, rearme y calibración |
| STM32 → ESP32 → celular | Fallas graves, regreso después de un corte y regreso desde Manual |
| ESP32 → STM32 | Hora y estado de la conexión |

## Si algo falta

- Sin PC: el equipo funciona y los avisos al celular siguen saliendo.
- Sin WiFi: no salen avisos ni se ve el dashboard.
- Sin ESP32: el display y el encoder siguen disponibles.

## Hora

Se usa el RTC interno del STM32, sin batería. El ESP32 le pasa la hora al arrancar.

Mientras no tiene hora, el equipo sigue en modo Automático (no pasa a Seguro, porque se apagaría la bomba):

| Función | Sin hora |
|---|---|
| Circulación y aireación | Funcionan |
| Ventilación | Funciona |
| Luz | Espera |
| Dosificación | Esquema de emergencia (ver [dosificación](04_dosing.md)) |
| Display | Muestra "Esperando hora" |

## Módulo WiFi

Decidido (2026-12-30): **ESP32-S3**. La placa de control se diseñó con el módulo ESP32-C3 SuperMini; falta adaptar el hardware.
