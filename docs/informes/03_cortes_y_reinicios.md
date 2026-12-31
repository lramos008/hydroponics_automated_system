# Informe 3: cortes y reinicios

Fecha: 30/12/2026.

## Objetivo

Comprobar que el sistema se recupera solo cuando algo se corta, y que el dashboard no muestra datos viejos como actuales.

## Procedimiento y resultados

| Situación | Cómo se provocó | Resultado |
|---|---|---|
| Caída del broker | Cerrar Mosquitto 20 s y volver a abrirlo, con el simulador andando | La placa se reconectó y todos los temas volvieron en menos de 1 s desde que se empezó a escuchar |
| STM32 apagado | Sin el simulador | `has/estado` pasa a `offline`; el dashboard muestra "Equipo desconectado", sin valores y con los botones bloqueados |
| Reinicio del ESP32 | Reiniciar la placa | Recupera la red guardada: WiFi a los 2 s y broker a los 16 s |
| Broker vacío | Reiniciar el broker sin mensajes retenidos y arrancar después el STM32 simulado | Aparecen todos los temas |

## Problema encontrado

Al reiniciarse, el STM32 no volvía a enviar el perfil, los ajustes ni la calibración. Se corrigió: cuando el ESP32 recibe `hola`, le responde también `pedir`, y el STM32 vuelve a mandar todo lo retenido.

## Sin probar

La caída del router WiFi provocada a propósito (hubo cortes espontáneos, ver el [informe 4](04_prueba_larga.md)).
