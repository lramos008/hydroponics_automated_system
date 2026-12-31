#pragma once
#include <stdbool.h>

// Cola hacia la tarea principal: el puente y el simulador corren solo en ella.
typedef enum { MSG_MQTT_CMD, MSG_USB_ON, MSG_USB_OFF, MSG_TIME, MSG_STATUS, MSG_STM32_LINE } msg_type_t;

void app_post(msg_type_t type, const char *data, int len);

// Red (net.c)
void net_start(void);
bool net_wifi_up(void);
bool net_mqtt_up(void);
void net_publish(const char *topic, const char *payload, int qos, bool retain);
void net_set_wifi(const char *ssid, const char *pass);
void net_set_broker(const char *uri, const char *user, const char *pass);

// Consola por USB (console.c)
void console_start(void);
