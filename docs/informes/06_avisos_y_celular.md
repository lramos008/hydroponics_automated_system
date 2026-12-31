# Informe 6: avisos al celular y dashboard en el celular

Fecha: 31/12/2026.

## Objetivo

Que las fallas graves lleguen al celular aunque no haya nadie en casa, y poder ver el equipo desde el teléfono.

## Diseño

- **Avisos:** el ESP32 los manda a un bot de Telegram por HTTPS, sin pasar por la PC. Verifica el certificado del servidor. Si no hay conexión, reintenta cada 15 s; si Telegram rechaza la clave, no insiste.
- **Dashboard:** la PC sirve la página en la red (puerto 8766) y Mosquitto atiende al celular en el 9002, con clave. El usuario del celular solo puede leer las mediciones y mandar comandos.
- El Mosquitto instalado no pudo servir la página por sí mismo, por eso se usa un servidor web aparte.

## Procedimiento y resultados

### Avisos

Se cargó en la placa una clave **falsa** para recorrer todo el camino sin un bot real.

| Prueba | Resultado |
|---|---|
| Aviso sin Telegram configurado | Se descarta y queda en el log |
| Aviso urgente enviado como lo haría el STM32, con clave falsa | La placa llega a Telegram por HTTPS y este responde HTTP 401; no reintenta |

Problema encontrado: ante un 401 la librería HTTP informa un error, y el equipo lo tomaba como falta de conexión, por lo que reintentaba para siempre. Se corrigió leyendo igual el código de respuesta.

### Dashboard en el celular

Probado en el navegador de la PC con pantalla de 375 × 812 y un broker de prueba, simulando el acceso desde otro equipo.

| Prueba | Resultado |
|---|---|
| Sin clave | Muestra la pantalla de ingreso |
| Clave incorrecta | La rechaza y la vuelve a pedir |
| Clave correcta | Muestra estado y mediciones |
| Pasar a Manual | El comando llega al broker |
| Publicar una medición con el usuario del celular | El broker lo descarta |
| Tests del dashboard | 53 de 53 |

## Prueba con el teléfono

Con el bot propio y los dos scripts de `tools/` ejecutados, se simuló una falla de la bomba de circulación (12:48).

| Prueba | Resultado |
|---|---|
| Aviso urgente | Telegram lo aceptó y llegó al celular |
| Dashboard en el celular | Abrió desde el teléfono, en la red de casa, y mostró la falla |
| Estado del equipo | Pasó a modo Seguro |

## Sin probar

- El reintento de un aviso tras un corte de WiFi.

## Limitaciones

- La página y la clave viajan sin cifrar dentro de la red local.
- La clave del bot queda guardada sin cifrar en la placa.
- Los avisos pendientes se guardan en RAM (hasta 8).
