// STM32 simulado: habla el mismo protocolo de líneas que el real.
// Sirve para probar el ESP32 y el dashboard sin la placa.
#pragma once
#include <stdint.h>

// Recibe cada línea que el "STM32" manda al ESP32.
typedef void (*has_sim_tx_t)(const char *line, void *ctx);

void has_sim_init(has_sim_tx_t tx, void *ctx);

// Versión que informa (por defecto "1.0").
void has_sim_set_version(const char *version);

// Línea que llega del ESP32 (se modifica al analizarla).
void has_sim_rx(char *line);

// Avanza la simulación dt segundos y publica.
void has_sim_step(double dt);
