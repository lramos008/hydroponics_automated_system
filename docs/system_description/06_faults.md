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

## A definir

- Con qué servicio se manda el aviso y quién lo envía (propuesta: el ESP32, sin depender de la PC).

## Cortes de luz

Cuando vuelve la energía, el equipo retoma solo y avisa al celular:

- Hace el chequeo inicial y arranca en modo Automático.
- Conserva la cuenta de dosis del día, para no dosificar de más.
- Descarta una calibración a medias y mantiene la anterior.

El RTC no tiene batería: después de un corte, el ESP32 le tiene que pasar la hora al STM32.
