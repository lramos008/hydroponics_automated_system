#include "has_proto.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint16_t has_crc16(const char *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint16_t)((uint8_t)data[i] << 8);
        for (int b = 0; b < 8; b++) {
            crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
        }
    }
    return crc;
}

int has_frame_encode(char *out, size_t size, const char *type, const char *data_json)
{
    int n = snprintf(out, size, "{\"t\":\"%s\",\"d\":%s}", type, data_json);
    if (n < 0 || (size_t)n + 6 > size) {  // '*' + 4 dígitos + '\0'
        return -1;
    }
    snprintf(out + n, size - n, "*%04X", has_crc16(out, n));
    return n + 5;
}

bool has_frame_check(char *line)
{
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n')) {
        line[--len] = '\0';
    }
    if (len < 6 || line[len - 5] != '*') {
        return false;
    }
    char *end = NULL;
    unsigned long crc = strtoul(line + len - 4, &end, 16);
    if (end != line + len || crc != has_crc16(line, len - 5)) {
        return false;
    }
    line[len - 5] = '\0';
    return true;
}

const has_topic_t *has_topic_find(const char *type)
{
    static const has_topic_t topics[] = {
        {"sensores", false, 0},  {"lecturas", false, 0},
        {"actuadores", true, 1}, {"dosis", true, 1},
        {"ajustes", true, 1},    {"calibracion", true, 1},
        {"perfil", true, 1},     {"equipo", true, 1},
        {"alarmas", false, 1},   {"eventos", false, 1},
        // Bloques de la SD a pedido: si se pierde uno, el dashboard lo vuelve a pedir.
        {"registro", false, 0},
        // Respuesta al pedido de actualizar el firmware del STM32.
        {"actualizacion", false, 0},
    };
    for (size_t i = 0; i < sizeof(topics) / sizeof(topics[0]); i++) {
        if (type && strcmp(type, topics[i].type) == 0) {
            return &topics[i];
        }
    }
    return NULL;
}
