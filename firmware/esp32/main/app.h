#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Cola hacia la tarea principal: el puente y el simulador corren solo en ella.
typedef enum { MSG_MQTT_CMD, MSG_USB_ON, MSG_USB_OFF, MSG_TIME, MSG_STATUS, MSG_STM32_LINE, MSG_MQTT_ACK } msg_type_t;

void app_post(msg_type_t type, const char *data, int len);

#define TZ_MIN (-180)  // Argentina

// Avisos al celular (avisos.c)
void avisos_start(void);
void avisos_send(const char *msg, bool urgent);
int avisos_pending(void);

// Red (net.c). La configuración queda en NVS.
void config_load(const char *key, char *out, size_t size);
void config_save(const char *key, const char *value);
void net_start(void);
bool net_wifi_up(void);
bool net_mqtt_up(void);
int net_publish(const char *topic, const char *payload, int qos, bool retain);
void net_set_wifi(const char *ssid, const char *pass);
void net_set_broker(const char *uri, const char *user, const char *pass);

// Consola por USB (console.c)
void console_start(void);
// Mientras está en binario, lo que llega no se interpreta: se lee con console_read_binary.
void console_binary(bool on);
size_t console_read_binary(uint8_t *data, size_t len, int timeout_ms);

// main.c: corta la copia por USB para no mezclar texto con la grabación.
void app_pause_usb_mirror(void);
