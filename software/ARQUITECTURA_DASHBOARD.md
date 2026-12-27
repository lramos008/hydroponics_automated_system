# HAS (hydroponics_automated_system): arquitectura para el dashboard

Proyecto final de ingeniería electrónica: sistema de hidroponía automatizado.
Este documento es el punto de partida para desarrollar el dashboard. Fecha: 2026-12-26.

Cada punto está marcado como **definido**, **propuesto** (recomendado, falta confirmar) o **pendiente**.

## 1. Objetivo

Un dashboard para la demostración del proyecto: ver mediciones y estado de las cargas, recibir alarmas y mandar comandos.

- **Definido:** el ESP32 le pasa los datos a la PC; no sirve él la página.
- **Definido:** un solo dispositivo por casa, conectado por WiFi.
- **Propuesto para la demo:** todo local en la notebook, con Mosquitto y un dashboard propio en HTML. Sin backend, base de datos ni nube.

## 2. Arquitectura

```
STM32F401RE ──UART──> ESP32-C3 ──WiFi/MQTT (1883)──> Mosquitto (PC) ──WebSockets (9001)──> dashboard.html
                                                                        (mqtt.js)
```

| Parte | Rol | Estado |
|---|---|---|
| STM32F401RE | Toda la lógica de control, sensores, cargas, display + encoder, datalogging en SD, RTC interno | Definido |
| ESP32-C3 Super Mini | WiFi. Puente entre STM32 y la PC. También resetea/programa el STM32 | Definido |
| Enlace STM32 ↔ ESP32 | UART con un JSON por línea | Propuesto |
| Mosquitto | Broker MQTT en la PC | Propuesto |
| Dashboard | HTML + JavaScript, conectado al broker por WebSockets | Propuesto |

El control no depende del dashboard: sin WiFi o sin PC, el STM32 sigue funcionando.

El historial largo queda en la SD. Los gráficos del dashboard muestran lo recibido desde que se abrió la página. Solo si hace falta ver días anteriores se agrega un script en Python con SQLite.

## 3. Mediciones

| Clave | Medición | Unidad |
|---|---|---|
| `ph` | pH | - |
| `ec` | Conductividad | mS/cm |
| `t_agua` | Temperatura del agua (DS18B20) | °C |
| `t_amb` | Temperatura ambiente | °C |
| `hum` | Humedad ambiente | % |
| `luz` | Intensidad de luz | klx |
| `nivel` | Switch de nivel (1 = OK) | - |
| `flujo` | Flujo de circulación | L/min |

## 4. Cargas

| ID | Carga | Alimentación | Supervisión |
|---|---|---|---|
| `circ` | Bomba de circulación | 220 V AC | CT + flujo |
| `aire` | Bomba de aire | 220 V AC | CT |
| `luz` | Grow light | 220 V AC | CT / sensor de luz |
| `nut_a` | Nutriente A (peristáltica) | 12 V | INA219 |
| `nut_b` | Nutriente B (peristáltica) | 12 V | INA219 |
| `ph_down` | Corrector pH- (peristáltica) | 12 V | INA219 |
| `fan` | Ventilador | 12 V | Tacómetro |

Estados de cada carga: `off`, `arrancando`, `on`, `falla`.
Diagnóstico por consumo: sin consumo, normal, exceso.
El sistema corrige el pH solo hacia abajo.

## 5. Lógica del equipo (contexto para el dashboard)

Máquina de estados **jerárquica** (definido), en C puro y testeable en PC:

- **Máquina principal** (propuesta): Inicio, Automático, Manual, Calibración, Seguro.
- **Submáquinas en paralelo** (propuesta): circulación, aireación, iluminación, ventilación, dosificación.
- **Supervisor por carga:** OFF → ARRANCANDO → ON → FALLA.

Reglas que el dashboard tiene que respetar (propuestas):

- El dashboard y el encoder **piden** cambios; el STM32 decide si los permite.
- Las protecciones mandan sobre cualquier orden, también en Manual.
- Dosificar requiere circulación funcionando y nivel correcto.
- Si falla una carga, se apaga esa y se bloquea lo que dependa de ella; el resto sigue (modo degradado).

**Calibración (definido):** solo pH y EC, guiada paso a paso, tanto en el equipo como en el dashboard. La dosificación queda bloqueada mientras dura. Detalle y protocolo propuesto en `dashboard/README.md`.

## 6. Protocolo MQTT (propuesto)

| Tema | Sentido | Ejemplo |
|---|---|---|
| `has/sensores` | equipo → PC | `{"ph":6.1,"ec":1.6,"t_agua":21.4,"t_amb":24.8,"hum":58,"luz":14,"nivel":1,"flujo":4.2}` |
| `has/actuadores` | equipo → PC, al cambiar (retained) | `{"modo":"auto","cargas":{"circ":"on","aire":"on","luz":"on","nut_a":"off","nut_b":"falla","ph_down":"off","fan":"off"}}` |
| `has/alarmas` | equipo → PC | `{"hora":"13:52","carga":"nut_b","msg":"Sin consumo"}` |
| `has/estado` | ESP32 → PC (retained, Last Will) | `online` / `offline` |
| `has/cmd` | PC → equipo (sin retained) | `{"modo":"manual"}` o `{"carga":"fan","on":true}` |

El formato de los ajustes (setpoints) dentro de `has/cmd` está **pendiente**.

**Comandos confirmados:** la web muestra una carga encendida recién cuando llega el nuevo estado por `has/actuadores`, no al apretar el botón.

## 7. Pantalla (según el mockup)

Mockup: https://claude.ai/artifact/T8CWjnnoDxc12hPvutrDrF (privado; tiene versión PC y celular).

De arriba hacia abajo:

1. Título "HAS · Hidroponía", estado de conexión y hora de la última actualización.
2. Selector Automático / Manual.
3. Banner de falla activa.
4. Tarjetas de mediciones con su estado.
5. Actuadores: nombre, tipo de supervisión, lectura, estado y botón (habilitado solo en Manual y sin falla).
6. Dosificación (estado y dosis del día) y Ajustes (pH máximo, EC mínima, horario de luz).
7. Gráficos de pH y EC con banda objetivo, y lista de eventos.

En el celular: conexión, modo, falla, mediciones principales y actuadores.

Estilo: fondo `#F4F7F5`, texto `#14261F`, verde `#14523C`, falla `#A3261B`, azul del gráfico de EC `#1D5F8A`. Fuentes Inter y Space Grotesk.

Los rangos del mockup (pH 5,5–6,5; EC 1,4–1,8 mS/cm) y sus valores son **de ejemplo**.

## 8. Para la demostración (propuesto)

- Usar una red propia (router chico o hotspot del celular), no el WiFi de la facultad.
- Mostrar una falla en vivo desconectando una carga de baja tensión.
- Mostrar un comando de ida y vuelta con confirmación.
- Tener un simulador que publique datos si falla el equipo, indicando que son simulados.
- Modo demo con tiempos acortados (es del firmware).
- El dashboard tiene que funcionar sin internet: guardar `mqtt.js` y las fuentes como archivos locales.

## 9. Orden de trabajo sugerido

1. `mosquitto.conf` con los listeners 1883 (MQTT) y 9001 (WebSockets).
2. Simulador en Python que publique los temas de la sección 6 y responda a `has/cmd`.
3. `dashboard.html` contra el simulador.
4. Firmware del ESP32 (puente UART ↔ MQTT).
5. Integración con el STM32.

## 10. Pendiente de definir

- Circulación continua o por intervalos.
- Qué hace el sistema después de un corte de luz.
- Formato de los ajustes y del enlace UART.
- Usuario y contraseña en Mosquitto (recomendado antes de conectar el equipo a la red).
