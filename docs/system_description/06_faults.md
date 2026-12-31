# Fallas y alarmas

## Fallas graves: el agua no puede circular

La bomba de circulación deja de funcionar o el tanque se queda sin solución.

- El equipo pasa a modo Seguro: apaga la bomba y la dosificación.
- Salta una **alarma urgente**: aviso al celular y mensaje parpadeando en el display. No se agrega buzzer.
- El aviso va al celular porque lo habitual es que no haya nadie en la casa.
- Sale del modo Seguro cuando se resuelve la causa y alguien rearma.

## Fallas menores: el resto puede seguir

Se apaga o se bloquea solo lo que falló y se avisa.

| Falla | Qué se bloquea |
|---|---|
| Lectura inválida de pH o EC | Dosificación |
| Bomba dosificadora | Dosificación |
| Aireación, luz o ventilador | Solo esa carga |
| Sin WiFi o sin PC | Nada: el equipo sigue funcionando |

## Avisos al celular

Decidido (2026-12-31): van por un bot de **Telegram** y los manda el ESP32 directo por internet, sin depender de la PC.

- Las fallas graves salen marcadas como urgentes y con la hora.
- Si no hay conexión, se reintentan hasta que salen. Se guardan hasta 8.

## Alarmas y eventos durante un corte

Decidido (2026-12-31): el ESP32 guarda las alarmas y los eventos hasta que el broker confirma que los recibió, y los vuelve a enviar al reconectar. Salen con la hora en que ocurrieron, no con la del envío.

- Guarda hasta 32. Si se llena, descarta el más viejo.
- Un mensaje puede llegar repetido si se cortó justo antes de la confirmación.
- Se guardan en RAM: se pierden si el ESP32 se reinicia o se corta la luz.
- Las mediciones no se guardan (enseguida llega otra) y los estados se vuelven a pedir al STM32.

## A definir

- Qué hacer si no hay conexión durante mucho tiempo o el ESP32 se reinicia: hoy los avisos pendientes se guardan en RAM y se pierden.

## Cortes de luz

Cuando vuelve la energía, el equipo retoma solo y avisa al celular:

- Hace el chequeo inicial y arranca en modo Automático.
- Conserva la cuenta de dosis del día, para no dosificar de más.
- Descarta una calibración a medias y mantiene la anterior.

El RTC no tiene batería: después de un corte, el ESP32 le tiene que pasar la hora al STM32.
