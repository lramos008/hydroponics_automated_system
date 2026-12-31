// Consola por el USB (USB Serial/JTAG). No hace eco: las claves no se repiten.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "driver/usb_serial_jtag.h"
#include "driver/usb_serial_jtag_vfs.h"
#include "esp_console.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "app.h"
#include "has_proto.h"

static const char HELP[] =
    "Comandos:\n"
    "  wifi \"red\" \"clave\"               guarda la red y se conecta\n"
    "  broker mqtt://IP:1883 [usuario clave]\n"
    "  estado                           estado del equipo y la red\n"
    "  usb on|off                       copia por USB lo que se publica (@tema datos)\n"
    "  cmd {json}                       como un mensaje en has/cmd\n"
    "  hora <epoch>                     pone la hora sin internet\n";

static void run(char *line)
{
#if CONFIG_HAS_LINK_USB
    // Una linea del protocolo del STM32 (empieza con '{').
    if (line[0] == '{') {
        app_post(MSG_STM32_LINE, line, strlen(line));
        return;
    }
#endif
    // cmd lleva JSON: no se separa en argumentos.
    if (!strncmp(line, "cmd ", 4)) {
        app_post(MSG_MQTT_CMD, line + 4, strlen(line + 4));
        return;
    }
    char *argv[5];
    size_t argc = esp_console_split_argv(line, argv, 5);
    if (argc == 0) return;
    if (!strcmp(argv[0], "wifi") && argc == 3) {
        net_set_wifi(argv[1], argv[2]);
        printf("Red guardada\n");
    } else if (!strcmp(argv[0], "broker") && (argc == 2 || argc == 4)) {
        net_set_broker(argv[1], argc == 4 ? argv[2] : "", argc == 4 ? argv[3] : "");
        printf("Broker guardado\n");
    } else if (!strcmp(argv[0], "estado")) {
        app_post(MSG_STATUS, NULL, 0);
    } else if (!strcmp(argv[0], "usb") && argc == 2) {
        app_post(strcmp(argv[1], "on") ? MSG_USB_OFF : MSG_USB_ON, NULL, 0);
    } else if (!strcmp(argv[0], "hora") && argc == 2) {
        struct timeval tv = {.tv_sec = (time_t)strtoll(argv[1], NULL, 10)};
        settimeofday(&tv, NULL);
        app_post(MSG_TIME, NULL, 0);
    } else {
        printf("%s", HELP);
    }
}

static void console_task(void *arg)
{
    static char line[HAS_LINE_MAX];
    size_t n = 0;
    while (true) {
        char c;
        if (usb_serial_jtag_read_bytes(&c, 1, portMAX_DELAY) != 1) continue;
        if (c == '\n' || c == '\r') {
            line[n] = '\0';
            if (n) run(line);
            n = 0;
        } else if (n < sizeof(line) - 1) {
            line[n++] = c;
        }
    }
}

void console_start(void)
{
    usb_serial_jtag_driver_config_t cfg = USB_SERIAL_JTAG_DRIVER_CONFIG_DEFAULT();
    cfg.rx_buffer_size = 2048;
    cfg.tx_buffer_size = 4096;
    ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&cfg));
    usb_serial_jtag_vfs_use_driver();
    xTaskCreate(console_task, "consola", 6144, NULL, 4, NULL);
}
