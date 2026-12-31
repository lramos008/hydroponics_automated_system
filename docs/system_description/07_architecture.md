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

## Dashboard en el celular

Decidido (2026-12-31): se abre en el navegador del celular, **solo dentro de la red WiFi de casa** y con clave. La página la sirve la PC, que tiene que estar encendida. Desde afuera llegan únicamente los avisos.

## Registros en la SD

Decidido (2026-12-31):

- El STM32 guarda en la SD una línea de mediciones por minuto, y los eventos y las alarmas cuando ocurren, en archivos por día.
- Se borran solos los días más viejos, así no hay que sacar la tarjeta. **A definir:** cuántos días se conservan (propuesta: 365).
- **A definir:** dónde se guarda lo que ocurre mientras no hay hora.
- Desde el dashboard se pueden traer los últimos N días o un período entre dos fechas (hasta 92 días), o todos los registros, con un aviso de que puede tardar, y guardarlos en CSV ([protocolo](08_protocols.md)).
- Los CSV van sin acentos ni eñes, porque según el programa con que se abran se ven mal.

## Actualización del equipo

Decidido (2026-12-31). El usuario no tiene por qué saber qué microcontroladores hay ni manejar archivos: actualiza "el equipo".

- El equipo tiene un número de versión y lo informa.
- El dashboard trae el paquete de la última versión (número, novedades y firmware). Si es más nueva que la del equipo, la ofrece con un botón "Actualizar", y muestra una sola barra de avance.
- El equipo se prepara solo: apaga las cargas, se actualiza y vuelve a Automático. No se actualiza si está en modo Seguro o calibrando.
- Si falla, se puede reintentar; si el equipo quedó sin responder, se ofrece reinstalar.
- La carga de un `.bin` suelto queda para el técnico (`?tecnico` en la dirección).

**Trabajo futuro:** bajar las versiones desde internet, actualizar también el módulo WiFi (hoy solo se actualiza el STM32) y firmar el paquete.

### Cómo se graba el STM32

Decidido (2026-12-31):

- Desde el dashboard se sube el `.bin`; el ESP32 lo guarda entero, verifica su CRC y recién entonces lo graba con el bootloader de fábrica del STM32 (en ROM, así que una grabación fallida se puede repetir).
- Antes de grabar, el ESP32 le pide al STM32 que se prepare; si el STM32 no responde, graba sin preguntarle, para poder recuperarlo.
- El ESP32 maneja BOOT0 y NRST del STM32 (GPIO4 y GPIO5 en el firmware).
- El último sector de la flash (128 KB) queda para calibración y perfil: el firmware puede ocupar hasta 384 KB.

Para el hardware y el STM32:

- Las cargas tienen que quedar apagadas por hardware mientras el STM32 está en reset o en el bootloader.
- **A confirmar en la AN2606:** qué UART escucha el bootloader del F401. El proyecto de CubeMX usa USART2 (PA2 y PA3); si el bootloader usa USART1 (PA9 y PA10), el enlace con el ESP32 tiene que ir por ahí.
- **A definir:** cómo se detecta un firmware grabado que arranca pero funciona mal.

## Si algo falta

- Sin PC: el equipo funciona y los avisos al celular siguen saliendo.
- Sin WiFi: no salen avisos ni se ve el dashboard. Las alarmas y los eventos quedan guardados en el ESP32 y llegan al volver la conexión ([fallas](06_faults.md)).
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
