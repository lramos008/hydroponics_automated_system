# Informe 7: descarga de los registros de la SD

Fecha: 31/12/2026.

## Objetivo

Traer al dashboard los registros que el equipo guarda en la SD, sin sacar la tarjeta: los últimos N días o un período.

## Diseño

- El dashboard pide de a un día y de a bloques; el STM32 solo responde. El control no se interrumpe y el ESP32 no tiene que almacenar nada.
- Si un bloque no llega, se vuelve a pedir.
- El resultado son dos CSV (mediciones y eventos), separados por comas, con punto decimal y sin acentos.
- Además de los últimos N días y de un período, se pueden traer todos los registros, con un aviso de la demora.

El formato está en el [protocolo](../system_description/08_protocols.md).

## Procedimiento

El STM32 simulado genera los registros (una línea por minuto, hasta 30 días). Se probó la lógica en la PC y después la cadena completa: dashboard → Mosquitto → WiFi → ESP32 → COM3 → simulador, y vuelta.

## Resultados

| Prueba | Resultado |
|---|---|
| Tests en la PC del STM32 simulado | 2406 verificaciones, 0 fallas |
| Tests del dashboard (rangos, armado del CSV, reintentos) | 57 de 57 |
| Todos los registros por la cadena completa (30 días) | 42597 filas de mediciones y 177 eventos, en menos de 4 minutos |
| Últimos 3 días por la cadena completa | 3669 filas de mediciones y 15 eventos en 10 s |
| Prueba de punta a punta del equipo | 42 de 42 |

Las 3669 filas son los dos días completos (1440 cada uno) y las del día en curso hasta el momento del pedido.

## Problemas encontrados

- El CSV empezaba con una marca (BOM) que en el teléfono se veía como `ï»¿`, y los acentos se veían mal. Se sacaron la marca y los acentos.
- El celular seguía mostrando la página vieja porque la tenía guardada. Se agregó la versión a los archivos y un servidor que pide no guardarlos.
- Durante la descarga completa la placa perdió 3 veces la conexión con el broker (envío sin completar en 10 s). La descarga se recuperó sola con los reintentos y terminó completa. No se sabe si la descarga favorece esos cortes o si son los mismos que se vieron en la [prueba larga](04_prueba_larga.md).

## Sin probar

- La escritura y lectura de una SD real: falta el firmware del STM32.
- La velocidad por la UART a 115200 baudios. Acá se usó el USB del ESP32. Como estimación, un día llevaría unos 10 s.
- Una descarga de meses o un año.
