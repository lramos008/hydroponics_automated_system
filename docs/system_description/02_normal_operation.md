# Funcionamiento normal

## Circulación

Continua.

## Luz de cultivo

Suplementaria a la luz natural. Tiene tres modos seleccionables:

| Modo | Quién decide | Cuándo enciende |
|---|---|---|
| Sensor | El sensor de luz | Cuando la luz no alcanza |
| Calendario | El horario | En los horarios de encendido y apagado, sin mirar el sensor |
| Mixto | Horario y sensor | Dentro del horario habilitado, solo si la luz no alcanza |

### Tope diario en modo Sensor

La planta tiene que recibir una cantidad de horas de luz por día. Cuando se alcanza el tope, la lámpara se apaga hasta que termina el día.

Las horas del tope y el inicio del día son ajustables y dependen de la planta (ver [perfiles](03_plant_presets.md)). Valores iniciales para lechuga: **16 horas, con el día empezando a las 06:00**.

### A definir

- Modo por defecto.
- Confirmar que el contador suma la luz natural y la de la lámpara.
- Si el tope también se aplica al modo Mixto.
- Desde dónde se elige el modo (equipo, dashboard o ambos).
- Franja horaria de los modos Calendario y Mixto.
- Nivel de luz por debajo del cual enciende (hay que medirlo con el sensor en el lugar).
- Margen y tiempo de espera para que la lámpara no prenda y apague seguido.
- Ubicación del sensor, para que la luz de la lámpara no altere la medición.

## Ventilación

El ventilador enciende cuando la temperatura ambiente **o** la humedad superan el valor de encendido del [perfil](03_plant_presets.md). Apaga cuando las dos están por debajo de su valor de apagado. La diferencia entre ambos valores evita que prenda y apague seguido.


