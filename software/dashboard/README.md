# Dashboard HAS

Dashboard local en HTML + JavaScript, sin dependencias ni build. Por defecto
usa un **equipo simulado** dentro del navegador: no necesita la placa, el ESP32,
Mosquitto ni internet.

## Usar

Ejecutar una vez **`Crear acceso directo.cmd`** (doble clic): deja en el
escritorio "HAS Hidroponia". Al abrirlo arranca el broker, el equipo simulado
(sin ventana) y el dashboard; al cerrar la ventana se cierra todo. Si se mueve
la carpeta, hay que crear el acceso directo de nuevo.

- **`Demo con controles.cmd`**: igual, pero el equipo simulado se ve y permite
  provocar fallas, subir el pH, vaciar el tanque o cortar el WiFi.
- Sin Mosquitto instalado (`winget install EclipseFoundation.Mosquitto`), el
  acceso directo abre el dashboard con su simulador interno.

Abrir `dashboard.html` con doble clic usa el simulador interno, sin broker.
Para desarrollo se puede servir en localhost:
```powershell
powershell -ExecutionPolicy Bypass -File .\serve.ps1
```

y entrar a http://localhost:8765/dashboard.html

Abajo de la página están los **controles del simulador**: falla en una carga,
pH alto, tanque vacío y corte de WiFi.

## Tests

Abrir `tests/tests.html` (con doble clic o en http://localhost:8765/tests/tests.html).
El título de la pestaña muestra el resultado.

## Estructura

| Archivo | Qué hace |
|---|---|
| `js/config.js` | Temas MQTT, sensores, cargas, rangos y bloqueos |
| `js/profiles.js`, `js/profile-ui.js` | Perfiles de plantas: lechuga, albahaca y propios (guardados en el navegador) |
| `js/protocol.js` | Valida lo que llega y arma comandos |
| `js/store.js` | Estado; solo cambia con mensajes del equipo |
| `js/view-model.js`, `js/ui.js`, `js/chart.js` | Pantalla |
| `js/sim/device.js` | Equipo simulado (reglas de la sección 5 de la arquitectura) |
| `js/transport/` | Transporte intercambiable: simulador o MQTT |

## MQTT

```
equipo-simulado.html  <──>  Mosquitto (ws 9001)  <──>  dashboard.html?fuente=mqtt
```

El equipo simulado ocupa el lugar del STM32 + ESP32. Para usar el equipo real,
no se arranca el simulado y el ESP32 publica los mismos temas. Hay que:

- abrir en el broker un `listener 1883` para la red, con usuario y contraseña
  (ver `mqtt/mosquitto.conf`; antes, detener el servicio `mosquitto` de Windows);
- publicar `has/estado` = `online` (retenido, con Last Will `offline`). El valor
  `simulado` es el que hace aparecer el aviso "DATOS SIMULADOS";
- retener `has/actuadores`, `dosis`, `ajustes`, `calibracion` y `estado`.

`lib/mqtt.min.js` es mqtt.js 5.18.1 (licencia MIT).
## Agregados al protocolo (propuestos, faltan confirmar)

La arquitectura no definía estos datos y la pantalla los necesita:

| Tema | Sentido | Ejemplo |
|---|---|---|
| `has/lecturas` | equipo → PC | `{"circ":0.62,"fan":1800}` (A; rpm en `fan`) |
| `has/dosis` | equipo → PC (retained) | `{"hoy":{"nut_a":1,"nut_b":1,"ph_down":0},"max":{"nut_a":8,"nut_b":8,"ph_down":6}}` |
| `has/ajustes` | equipo → PC (retained) | `{"ph_max":6.5,"ec_min":1.4,"luz_on":"07:00","luz_off":"23:00"}` |
| `has/eventos` | equipo → PC | `{"hora":"13:30","carga":"fan","msg":"Apagado automático"}` (también rechazos) |
| `has/cmd` | PC → equipo | `{"ajustes":{...como has/ajustes}}` o `{"reset":"nut_b"}` |

Para que no venzan los datos, el equipo tiene que publicar `has/sensores` al
menos cada 10 s.

## Perfil, equipo y modo Seguro

Definidos en `docs/system_description/08_protocols.md`: el dashboard muestra y manda el
perfil completo (`has/perfil`), avisa si se usa el encoder (`has/equipo`) y en modo
Seguro ofrece el rearme (`{"rearme":true}`).

## Calibración de pH y EC

Se hace desde el dashboard o desde el equipo. El equipo lleva los pasos y
publica en qué fase está; la pantalla solo guía, así que también muestra una
calibración iniciada con el encoder.

- pH: buffers 7,00 y 4,01. EC: patrones 1,413 y 2,764 mS/cm, con la temperatura
  cargada a mano (vale para los dos).
- La dosificación queda bloqueada hasta confirmar que la sonda volvió al tanque.
- Sin actividad durante 10 minutos, se cancela.
- La sonda que se calibra no se publica en `has/sensores`.

| Tema | Ejemplo |
|---|---|
| `has/calibracion` (retained) | `{"fase":"medir","sensor":"ph","paso":1,"crudo":1.2,"estable":true,"ultima":{"ph":null,"ec":null}}` |
| `has/cmd` | `{"cal":"iniciar","sensor":"ec","temp":25}`, `{"cal":"capturar"}`, `guardar`, `cancelar`, `terminar` |

Fases: `inactiva`, `medir`, `resultado` y `volver` (`guardado`: true/false).
El resultado de pH es `{"ok":true,"valor":97.0}` (% de la pendiente ideal) y el de
EC `{"ok":true,"valor":1.064,"offset":-0.032}` (EC = valor × lectura + offset).

Los criterios de aceptación (pH: pendiente 85–105 %; EC: ganancia 0,7–1,3 y
offset de hasta ±0,2 mS/cm) y la estabilidad simulada (8 s) son valores de ejemplo.

## Limitaciones

- Los rangos, tiempos de dosis y límites diarios son valores de ejemplo. El
  contador de dosis se reinicia a medianoche; en el equipo real además debería
  guardarse para que un corte de luz no lo ponga en cero.
- El historial de los gráficos es el recibido desde que se abrió la página.
- Sin Inter ni Space Grotesk instaladas, usa las fuentes del sistema.
