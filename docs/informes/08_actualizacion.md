# 8. Actualización del STM32 desde el dashboard

31 de diciembre de 2026.

## Objetivo

Grabar el firmware del STM32 desde el dashboard, a través del ESP32, sin tener todavía el STM32.

## Cómo se hizo

El ESP32 implementa el cliente del bootloader de fábrica (AN3155). La PC imita el bootloader por el mismo puerto COM del simulador: responde los comandos, lleva una copia de la flash y demora lo que tardaría la UART a 115200 baudios.

## Resultados

Firmware de prueba de 64 KB (una tabla de vectores válida y relleno).

| Prueba | Resultado |
|---|---|
| Tests en la PC (cliente del bootloader y STM32 simulado) | 2786 verificaciones, 0 fallas |
| Tests del dashboard | 60 de 60 |
| Grabación completa desde el dashboard | unos 23 s; lo grabado es idéntico al archivo |
| Falla a mitad de la grabación | el dashboard avisa "Falló la grabación" y el equipo queda desconectado |
| Volver a grabar con el STM32 mudo | se recupera |

## Lo que ve el usuario

En una segunda etapa la carga de archivos se cambió por "Actualización del equipo": versión instalada, versión disponible y un botón. Desde Automático, la versión pasó de 1.0 a 1.1 y el equipo volvió solo a Automático. El paquete usado es de prueba, y el dashboard no lo ofrece a un equipo real en marcha.

## Problema encontrado

En una grabación la placa perdió el WiFi justo mientras grababa. La grabación terminó bien, pero el aviso final se perdió y el dashboard quedó en "Grabando 40 %". Ahora el resultado se envía con confirmación y, si no hay conexión, sale al reconectar. No se sabe si el corte tuvo relación con la grabación; en las siguientes no se repitió.

## Sin probar

- Un STM32 real: ni el bootloader, ni BOOT0 y NRST, ni la UART con paridad par por los pines.
- El reenvío del resultado forzando un corte durante la grabación (el cambio está grabado en la placa, pero el corte no se repitió).
- Un corte de WiFi mientras se sube el archivo.
- Un firmware grande: con 384 KB se estima que la grabación tarda más de 2 minutos.
