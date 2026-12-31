// Protocolo STM32 <-> ESP32 (docs/system_description/08_protocols.md).
// C puro, sin dependencias de ESP-IDF: se puede usar tal cual en el STM32.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HAS_LINE_MAX 1024

uint16_t has_crc16(const char *data, size_t len);

// Escribe {"t":type,"d":data}*CRC (sin '\n'). Devuelve el largo, o -1 si no entra.
int has_frame_encode(char *out, size_t size, const char *type, const char *data_json);

// Verifica el CRC y corta la línea en el '*'. Devuelve false si no es válida.
bool has_frame_check(char *line);

typedef struct {
    const char *type;
    bool retain;
    int qos;
} has_topic_t;

// Tema que se publica para ese tipo, o NULL si el tipo no se publica.
const has_topic_t *has_topic_find(const char *type);
