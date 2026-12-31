# Informe 4: funcionamiento prolongado y ahorro de energía del WiFi

Fecha: noche del 30 al 31/12/2026.

## Objetivo

Verificar que el sistema funciona durante horas sin perder memoria ni dejar comandos sin respuesta, y ver si el ahorro de energía del WiFi afecta los cortes.

## Procedimiento

`scripts/prueba_larga.py`: el STM32 simulado envía mediciones cada 1 s y, cada minuto aproximadamente, se mandan dos comandos (pasar a Manual y volver a Automático). Se registran los huecos de más de 3 s en las mediciones, los comandos sin respuesta en 10 s, los cambios de estado, los errores de la placa y la memoria libre.

Se hizo una corrida con el ahorro de energía que trae ESP-IDF por defecto (*modem sleep* mínimo) y otra desactivándolo (`WIFI_PS_NONE`).

## Resultados

| | Con ahorro | Sin ahorro |
|---|---|---|
| Duración | 58 min (se detuvo antes) | 120 min |
| Huecos de más de 3 s | 19 | 4 |
| Huecos por hora | cerca de 20 | 2 |
| Corte más largo | 37,5 s | 40,3 s |
| Comandos sin respuesta | 0 de 60 (a los 30 min) | 1 de 238 |
| Peor demora de respuesta (incluye abrir el cliente en la PC) | 3,0 s (a los 30 min) | 4,2 s |
| Memoria libre | 243520 bytes al inicio; sin medida final | 243448 → 243368 bytes |
| Mediciones recibidas | 1806 en los primeros 30 min | 7109 en 120 min (cerca del 98,6 %) |

En las dos corridas hubo un corte largo con el mismo patrón: la placa no logra completar un envío en 10 s, da la conexión con el broker por caída y se reconecta sola unos 15 s después. El WiFi no registró desconexión.

## Análisis

- La señal medida en la placa fue de **-75 dBm**, que es débil (se midió en la corrida sin ahorro).
- La red del lugar usa un repetidor que funciona mal: con el celular también se corta la conexión.
- Desactivar el ahorro de energía coincidió con muchos menos huecos cortos. El corte largo no cambió.

## Conclusión

El sistema respondió durante las 2 horas y se recuperó solo de los cortes, sin indicios de pérdida de memoria. Los cortes no afectan al cultivo, porque el control lo hace el STM32 y no depende de la red. La causa más probable es la señal débil, **aunque no está demostrado**. El firmware queda con el ahorro de energía desactivado, ya que el equipo va enchufado.

## Limitaciones

- Una sola corrida de cada caso, a horas distintas y con distinta duración.
- La PC estaba en modo de bajo consumo de Windows (*Modern Standby*) durante las pruebas; no se sabe si influyó.
- Falta repetirla con buena señal para separar la causa.

Registros: [con ahorro](registros/04a_prueba_larga_con_ahorro.txt) y [sin ahorro](registros/04b_prueba_larga_sin_ahorro.txt).
