# Informe 2: puesta en marcha del WiFi

Fecha: 30/12/2026.

## Objetivo

Que el ESP32 se conecte solo a la red y al broker, y repetir la prueba de punta a punta por WiFi.

## Procedimiento

La red y la clave se cargan en la placa con `tools/Conectar WiFi.cmd`, que además deja Mosquitto corriendo. Luego se corre `prueba_integral.py --puerto-broker 1884`.

## Problema 1: la placa no entraba a la red

- **Síntoma:** `esp-tls: connect() error: Host is unreachable`, y la placa no aparecía en la red.
- **Diagnóstico:** se agregó al firmware un mensaje con el motivo de la desconexión. Mostró el motivo 201 (red no encontrada) y el nombre buscado: el script había tomado la etiqueta `SSID:` del archivo de texto como parte del nombre.
- **Solución:** el script ignora etiquetas como `SSID:` o `Clave:`.

## Problema 2: los mensajes tardaban unos 30 segundos

- **Síntoma:** la prueba de punta a punta dio **28 fallas**. Los comandos demoraban unos 29 s en tener respuesta.
- **Diagnóstico:** midiendo cada tramo, el comando llegaba a la placa en menos de 0,1 s, pero la respuesta tardaba en salir. El firmware publicaba con `esp_mqtt_client_enqueue`; la librería despachaba cerca de un mensaje encolado por segundo y descartaba los que esperaban más de 30 s. El equipo genera varios por segundo.
- **Solución:** publicar con `esp_mqtt_client_publish`.

## Resultados después de los cambios

| Medida | Antes | Después |
|---|---|---|
| Prueba de punta a punta | 28 fallas | 0 fallas |
| Respuesta a un comando | unos 29 s | menos de 0,1 s |

## Conclusión

El problema de la demora no se veía por USB, porque en ese modo la placa no publicaba por WiFi. Cada medio de comunicación hay que probarlo en las condiciones reales.
