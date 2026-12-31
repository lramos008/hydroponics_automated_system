# Informe 1: protocolo, puente y dashboard sin WiFi

Fecha: 30/12/2026.

## Objetivo

Verificar el protocolo y la lógica del puente antes de depender del WiFi.

## Procedimiento

1. Tests en la PC (compilados con gcc) del formato de línea, el CRC, el puente y el STM32 simulado.
2. Firmware grabado en la placa. El simulador en la PC hace de STM32 por COM3 y además lleva al broker lo que el ESP32 publica.
3. Prueba de punta a punta (`tools/prueba_integral.py`): manda comandos por MQTT y comprueba lo que el equipo publica.
4. Uso del dashboard desde la pantalla y sus tests propios.

## Resultados

| Prueba | Resultado |
|---|---|
| Tests en la PC del protocolo y el puente | 2125 verificaciones, 0 fallas |
| Prueba de punta a punta por USB | 42 de 42 |
| Tests del dashboard | 51 de 51 |
| En pantalla: Manual, ventilador, luz, aireación, calibración de pH, ajustes y rearme | Funcionó |

La prueba de punta a punta cubre modos, rechazos, modo Seguro y rearme, fallas menores, dosificación de pH, uso del encoder, perfiles, modo de luz y calibración de pH y EC.

## Observaciones

- La primera versión de la prueba corría el simulador dentro del ESP32, así que nada pasaba por un puerto serie. Se movió el simulador a la PC para que las líneas viajaran de verdad en los dos sentidos.
- Un test fallaba porque esperaba un motivo de rechazo viejo: con la bomba en falla el equipo ya está en modo Seguro. Se corrigió el test.
- En la ESP32-S3, COM3 es el USB nativo: se prueban el protocolo y el puente, no los pines de la UART.
