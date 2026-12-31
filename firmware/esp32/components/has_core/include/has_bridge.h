// Puente entre las líneas del STM32 y MQTT. No conoce UART ni WiFi.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define HAS_STM32_TIMEOUT_MS 15000
// Alarmas y eventos que se guardan hasta que el broker confirma que llegaron.
#define HAS_PENDING_MAX 32
#define HAS_PENDING_PAYLOAD 256

typedef struct {
    // Devuelve el número de mensaje MQTT (> 0), o -1 si no se pudo enviar.
    int (*publish)(const char *topic, const char *payload, int qos, bool retain);
    void (*to_stm32)(const char *line);  // sin '\n'
    void (*notify)(const char *msg, bool urgent);
} has_bridge_io_t;

// simulated: hace que has/estado diga "simulado" en vez de "online".
void has_bridge_init(const has_bridge_io_t *io, bool simulated);

// Línea recibida del STM32 (se modifica). Devuelve false si se descartó.
bool has_bridge_from_stm32(char *line, int64_t now_ms);

// Comando recibido por has/cmd. Devuelve false si no es un objeto JSON.
bool has_bridge_from_mqtt(const char *payload, int len);

void has_bridge_set_link(bool wifi, bool mqtt);
void has_bridge_set_time(int64_t epoch_utc, int tz_min);
void has_bridge_tick(int64_t now_ms);

// El broker confirmó la llegada del mensaje con ese número.
void has_bridge_published(int msg_id);

// Alarmas y eventos todavía sin confirmar.
int has_bridge_pending(void);

// Publica el estado y pide al STM32 todo lo retenido (cliente nuevo).
void has_bridge_resync(void);

// "online", "simulado" u "offline".
const char *has_bridge_state(void);
uint32_t has_bridge_dropped(void);
