# Protocolos de comunicación

Estado: **propuesta, a confirmar**. Sale de la [arquitectura](07_architecture.md) y del comportamiento descripto en los documentos 02 a 06. Implementada en `firmware/esp32/`.

```
STM32 ──UART──> ESP32 ──WiFi / MQTT──> Mosquitto (PC) ──WebSockets──> dashboard
                  └────────────────> celular (avisos)
```

## Reglas

- **Solo el STM32 decide.** El ESP32 transporta sin interpretar los comandos y la PC pide.
- **El estado manda.** No hay confirmaciones: un comando tuvo efecto cuando cambia el estado publicado. Si se rechaza, llega un evento `Rechazado: <motivo>`.
- **Nada depende de que llegue un mensaje.** El equipo funciona igual sin ESP32, sin WiFi o sin PC.

## 1. STM32 ↔ ESP32 (UART)

115200 baudios, 8N1, sin control de flujo. Un mensaje por línea:

Mientras no esté la placa de control, las mismas líneas van por el USB del ESP32 (mismo puerto COM que se usa para grabar), mezcladas con la consola: las del protocolo empiezan con `{`.

```
{"t":"<tipo>","d":<objeto>}*<CRC>\n
```

- `CRC`: CRC-16/CCITT-FALSE (polinomio 0x1021, inicial 0xFFFF) de todo lo anterior al `*`, en 4 dígitos hexadecimales. Para `123456789` da `29B1`.
- Largo máximo de línea: 1023 caracteres.
- Una línea con CRC malo, JSON inválido o tipo desconocido se descarta. No hay reintentos.

El código del formato (`components/has_core/has_proto.c`) es C sin dependencias de ESP-IDF, para usarlo también en el STM32.

### STM32 → ESP32

| `t` | Contenido | Cuándo | MQTT |
|---|---|---|---|
| `sensores` | mediciones | cada 1 s | `has/sensores` |
| `lecturas` | corriente o rpm por carga | cada 1 s | `has/lecturas` |
| `actuadores` | modo, causa de Seguro y estado de las cargas | al cambiar | retenido |
| `perfil` | perfil en uso | al cambiar | retenido |
| `equipo` | encoder en uso, hora válida | al cambiar | retenido |
| `dosis` | dosis del día y límite | al cambiar | retenido |
| `calibracion` | fase de la calibración | al cambiar | retenido |
| `ajustes` | parte del perfil que usa el dashboard actual | al cambiar | retenido |
| `alarmas` | `{"hora","msg","carga"}` | al ocurrir | QoS 1 |
| `eventos` | `{"hora","msg","carga"}` | al ocurrir | QoS 1 |
| `aviso` | `{"msg","urgente"}` | ver abajo | va al celular, no a la PC |
| `hola` | `{}` | al arrancar | el ESP32 responde `hora` y `enlace` |

`aviso` se manda en los tres casos de la arquitectura: falla grave (`urgente: true`), regreso después de un corte y regreso automático desde Manual.

### ESP32 → STM32

| `t` | Contenido | Cuándo |
|---|---|---|
| `cmd` | lo que llegó por `has/cmd`, sin cambios | al llegar |
| `hora` | `{"epoch":<UTC en s>,"tz_min":-180}` | al tener hora, cada 1 h y ante `hola` |
| `enlace` | `{"wifi":true,"mqtt":false}` | al cambiar y ante `hola` |
| `pedir` | `{}` | al conectar el broker: el STM32 vuelve a mandar todo lo retenido |

## 2. ESP32 ↔ PC (MQTT)

- Broker Mosquitto en la PC: ESP32 por 1883 (con usuario y clave), dashboard por WebSockets en 9001.
- Cada tipo `X` se publica en `has/X` con el contenido de `d`. Mediciones con QoS 0; el resto, QoS 1.
- El ESP32 se suscribe a `has/cmd` e ignora los comandos retenidos: un comando viejo no se ejecuta.
- `has/estado` (retenido, texto) lo genera el ESP32: `online`; `simulado` si los datos son inventados; `offline` si el STM32 calla más de 15 s o, por Last Will, si se cae el ESP32.

## 3. Contenido de los mensajes

### `sensores` y `lecturas`

```json
{"ph":6.1,"ec":1.2,"t_agua":21.4,"t_amb":24.8,"hum":58,"luz":14,"nivel":1,"flujo":4.2}
{"circ":0.62,"aire":0.11,"luz":0.45,"nut_a":0,"nut_b":0,"ph_down":0,"fan":1800}
```

EC en mS/cm, temperaturas en °C, humedad en %, luz en klx, flujo en L/min, corrientes en A y `fan` en rpm. La sonda que se está calibrando no se informa.

### `actuadores`

```json
{"modo":"seguro","causa":"nivel","cargas":{"circ":"off","aire":"on","luz":"off","nut_a":"off","nut_b":"off","ph_down":"off","fan":"off"}}
```

- `modo`: `auto`, `manual`, `calibracion` o `seguro` ([modos](05_operating_modes.md)).
- `causa`: solo en `seguro`: `nivel` o `circulacion` ([fallas](06_faults.md)).
- Cargas: `off`, `arrancando`, `on` o `falla`.

### `perfil` y `ajustes`

```json
{"nombre":"lechuga","horas_luz":16,"inicio_dia":"06:00","luz_modo":"calendario","luz_on":"06:00","luz_off":"22:00","luz_umbral":5,
 "ph_min":5.5,"ph_max":6.5,"ec_min":1.0,"ec_max":1.4,"fan_t_on":27,"fan_t_off":25,"fan_h_on":75,"fan_h_off":65,"agua_min":18,"agua_max":22}
```

`luz_modo`: `sensor`, `calendario` o `mixto` ([luz](02_normal_operation.md)). `ajustes` repite `ph_max`, `ec_min`, `luz_on` y `luz_off`; se puede quitar cuando el dashboard use `perfil`.

### `equipo`, `dosis` y `calibracion`

```json
{"encoder":false,"hora":true}
{"hoy":{"nut_a":1,"nut_b":1,"ph_down":0},"max":{"nut_a":8,"nut_b":8,"ph_down":6}}
{"fase":"medir","sensor":"ph","paso":1,"crudo":1.2,"estable":true,"ultima":{"ph":null,"ec":null}}
```

Sin hora, `max` es la mitad ([emergencia](04_dosing.md)). Fases de calibración: `inactiva`, `medir`, `resultado` (agrega `resultado`: `ok`, `valor` y, en EC, `offset`) y `volver` (agrega `guardado`).

## 4. Comandos (`has/cmd`)

Un objeto con una sola orden:

| Orden | Ejemplo | El STM32 la rechaza si |
|---|---|---|
| Modo | `{"modo":"manual"}` o `"auto"` | está en Seguro o en calibración |
| Carga | `{"carga":"fan","on":true}` | no está en Manual o una protección lo impide |
| Rearmar una carga | `{"reset":"nut_b"}` | — |
| Rearmar el modo Seguro | `{"rearme":true}` | la causa sigue presente |
| Perfil completo | `{"perfil":{…}}` | falta un valor, está fuera de rango o se usa el encoder |
| Ajustes sueltos | `{"ajustes":{"ph_max":6.3,"ec_min":1.1,"luz_on":"07:00","luz_off":"23:00"}}` | igual que el perfil |
| Calibración | `{"cal":"iniciar","sensor":"ec","temp":25}`; `capturar`, `guardar`, `cancelar`, `terminar` | está fuera de secuencia |

La lista de perfiles vive en la PC; el equipo solo guarda el que está en uso ([perfiles](03_plant_presets.md)).

### Solo con el STM32 simulado

`{"sim":{…}}` provoca situaciones de prueba: `"falla":"circ"`, `"limpiar":true`, `"nivel":0`, `"ph_alto":true`, `"encoder":true`, `"luz_natural":1`. El equipo real lo ignora.

## Pendiente

- `ajustes`: el dashboard ya usa `perfil`; se puede quitar.
- Servicio de avisos al celular: el ESP32 recibe `aviso` pero todavía no lo envía.
- Cifrado del enlace con el broker (hoy es solo para red local).
- Confirmar el modo de luz por defecto y el umbral del sensor.
