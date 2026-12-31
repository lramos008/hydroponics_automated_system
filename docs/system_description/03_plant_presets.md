# Perfiles de plantas

Los valores de referencia dependen de cada planta. En la demo, los perfiles sirven para mostrar el alcance.

## Equipo

- Tiene siempre un único perfil, el que está en uso.
- Ya viene con un perfil precargado, así funciona sin dashboard.
- Sin dashboard, sus valores se configuran con el encoder rotativo y el display.
- Guarda ese perfil, para seguir funcionando sin la PC.

## Dashboard

- Tiene la lista de perfiles, con dos precargados: lechuga y albahaca.
- Se elige cuál se manda al equipo; reemplaza al que estaba.
- Permite modificar los valores y crear perfiles propios.

## Quién manda

Conviven las dos formas de configurar:

- Mientras se está usando el encoder, manda el equipo y el dashboard no puede modificar.
- Lo que se guarda con el encoder queda guardado al dejar de usarlo.
- El dashboard lee los valores guardados en el equipo y muestra esos.
- Si no se está usando el encoder, el dashboard siempre puede modificar esos valores.

## Valores iniciales

Son valores generales de referencia.

| Parámetro | Lechuga | Albahaca |
|---|---|---|
| Horas de luz | 16 | 16 |
| Inicio del día | 06:00 | 06:00 |
| pH | 5,5 a 6,5 | 5,5 a 6,5 |
| EC (mS/cm) | 1,0 a 1,4 | 1,0 a 1,6 |
| Ventilador: enciende / apaga (°C) | 27 / 25 | 30 / 27 |
| Ventilador por humedad: enciende / apaga (%) | 75 / 65 | 70 / 60 |
| Temperatura del agua, solo aviso (°C) | 18 a 22 | 20 a 25 |

## A definir

- Con qué perfil viene el equipo (propuesta: lechuga).
- Cuándo se considera que se dejó de usar (propuesta: al salir del menú o tras un tiempo sin actividad).
