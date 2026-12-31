# Informe 5: alarmas y eventos durante un corte

Fecha: 31/12/2026.

## Problema

Revisando el código después de la [prueba larga](04_prueba_larga.md) se vio que el ESP32 descartaba lo que llegaba del STM32 mientras no había conexión. Una medición perdida no importa, porque enseguida llega otra, y los estados se vuelven a pedir al reconectar. Las alarmas y los eventos ocurren una sola vez: se perdían para siempre.

## Solución

El ESP32 guarda cada alarma y evento hasta que el broker confirma que lo recibió (PUBACK de QoS 1). Al reconectar vuelve a publicar, en orden, lo que quedó sin confirmar. Se guardan hasta 32 en RAM; si se llena, se descarta el más viejo.

## Procedimiento

1. Tests en la PC: envío confirmado, corte, reenvío en orden, envío sin confirmar y cola llena.
2. En la placa (`scripts/prueba_corte.py`): con el enlace funcionando se envía un evento; se cierra Mosquitto; se envían 3 eventos y 1 alarma como los mandaría el STM32; unos 50 s después se vuelve a abrir el broker.
3. Prueba de punta a punta por WiFi para comprobar que no se rompió nada.

## Resultados

| Prueba | Resultado |
|---|---|
| Tests en la PC | 2186 verificaciones, 0 fallas |
| Pendientes durante el corte | 4 |
| Mensajes recibidos al volver el broker | 4 de 4, en orden, una vez cada uno |
| Hora que muestran | la del momento en que ocurrieron (09:19:27 a 09:19:30), aunque llegaron a las 09:20:28 |
| Pendientes después | 0 |
| Prueba de punta a punta | 42 de 42 |

## Limitaciones

- La cola está en RAM: se pierde si el ESP32 se reinicia o se corta la luz.
- Un mensaje puede llegar repetido si el corte ocurre justo antes de la confirmación.
- La confirmación es del broker, no del dashboard: si el dashboard no está conectado, no los recibe.
- En la placa se probó la caída del broker, no la del WiFi.

Registros: [corte del broker](registros/05_alarmas_corte_broker.txt) y [prueba de punta a punta](registros/05_prueba_integral.txt).
