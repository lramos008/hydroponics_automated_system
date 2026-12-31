// Firmware del ESP32: puente STM32 <-> MQTT (docs/system_description/08_protocols.md).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "driver/uart.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "app.h"
#include "has_bridge.h"
#include "has_proto.h"
#include "has_sim.h"
#include "updater.h"

static const char *TAG = "has";
static QueueHandle_t queue;
static bool usb_mirror;

typedef struct {
    msg_type_t type;
    char *data;
    int len;
} msg_t;

void app_post(msg_type_t type, const char *data, int len)
{
    msg_t m = {type, NULL, len};
    if (data) {
        m.data = strndup(data, len);
        if (!m.data) return;
    }
    if (xQueueSend(queue, &m, pdMS_TO_TICKS(100)) != pdTRUE) free(m.data);
}

static int64_t millis(void) { return esp_timer_get_time() / 1000; }

void app_pause_usb_mirror(void) { usb_mirror = false; }

static int publish(const char *topic, const char *payload, int qos, bool retain)
{
    // La respuesta del STM32 es para el ESP32, no para el dashboard.
    if (!strcmp(topic, "has/actualizacion")) {
        updater_stm32_reply(payload);
        return 1;
    }
    if (usb_mirror) printf("@%s %s\n", topic, payload);
    return net_publish(topic, payload, qos, retain);
}

static void notify(const char *msg, bool urgent)
{
    ESP_LOGW(TAG, "AVISO%s: %s", urgent ? " URGENTE" : "", msg);
    avisos_send(msg, urgent);
}

#if CONFIG_HAS_LINK_USB

// El "STM32" es un programa en la PC; las lineas llegan por la consola.
static void to_stm32(const char *line) { printf("%s\n", line); }
static void stm32_start(void) {}
static void stm32_poll(void) {}

#elif CONFIG_HAS_LINK_INTERNO

static void to_stm32(const char *line)
{
    char copy[HAS_LINE_MAX];
    snprintf(copy, sizeof(copy), "%s", line);
    has_sim_rx(copy);
}

static void from_sim(const char *line, void *ctx)
{
    char copy[HAS_LINE_MAX];
    snprintf(copy, sizeof(copy), "%s", line);
    has_bridge_from_stm32(copy, millis());
}

static void stm32_start(void) { has_sim_init(from_sim, NULL); }

static void stm32_poll(void)
{
    static int64_t last;
    if (millis() - last >= 1000) {
        last = millis();
        has_sim_step(1);
    }
}

#else

static void to_stm32(const char *line)
{
    uart_write_bytes(CONFIG_HAS_UART_NUM, line, strlen(line));
    uart_write_bytes(CONFIG_HAS_UART_NUM, "\n", 1);
}

static void stm32_start(void)
{
    const uart_config_t cfg = {
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };
    ESP_ERROR_CHECK(uart_driver_install(CONFIG_HAS_UART_NUM, 4096, 4096, 0, NULL, 0));
    ESP_ERROR_CHECK(uart_param_config(CONFIG_HAS_UART_NUM, &cfg));
    ESP_ERROR_CHECK(uart_set_pin(CONFIG_HAS_UART_NUM, CONFIG_HAS_UART_TX, CONFIG_HAS_UART_RX,
                                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}

static void stm32_poll(void)
{
    static char line[HAS_LINE_MAX];
    static size_t n;
    static bool overflow;
    uint8_t buf[128];
    int got = uart_read_bytes(CONFIG_HAS_UART_NUM, buf, sizeof(buf), 0);
    for (int i = 0; i < got; i++) {
        if (buf[i] == '\n') {
            line[n] = '\0';
            if (!overflow) has_bridge_from_stm32(line, millis());
            n = 0;
            overflow = false;
        } else if (n < sizeof(line) - 1) {
            line[n++] = (char)buf[i];
        } else {
            overflow = true;
        }
    }
}

#endif

static void print_status(void)
{
    printf("stm32=%s wifi=%d mqtt=%d usb=%d descartadas=%lu pendientes=%d avisos=%d memoria_libre=%lu\n", has_bridge_state(),
           net_wifi_up(), net_mqtt_up(), usb_mirror, (unsigned long)has_bridge_dropped(), has_bridge_pending(), avisos_pending(),
           (unsigned long)esp_get_free_heap_size());
}

static void handle(const msg_t *m)
{
    switch (m->type) {
    case MSG_STM32_LINE:
        has_bridge_from_stm32(m->data, millis());
        break;
    case MSG_MQTT_CMD: {
        cJSON *cmd = cJSON_ParseWithLength(m->data, m->len);
        const cJSON *fw = cJSON_GetObjectItemCaseSensitive(cmd, "fw");
        if (fw) updater_command(fw);
        else if (!has_bridge_from_mqtt(m->data, m->len)) ESP_LOGW(TAG, "Comando inválido");
        cJSON_Delete(cmd);
        break;
    }
    case MSG_MQTT_ACK:
        has_bridge_published(atoi(m->data));
        break;
    case MSG_USB_ON:
        usb_mirror = true;
        has_bridge_resync();
        break;
    case MSG_USB_OFF:
        usb_mirror = false;
        break;
    case MSG_TIME:
        has_bridge_set_time((int64_t)time(NULL), TZ_MIN);
        break;
    case MSG_STATUS:
        print_status();
        break;
    }
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    queue = xQueueCreate(32, sizeof(msg_t));
    static const has_bridge_io_t io = {publish, to_stm32, notify};
#if CONFIG_HAS_LINK_UART
    has_bridge_init(&io, false);
#else
    has_bridge_init(&io, true);  // datos inventados
#endif
    stm32_start();
    net_start();
    avisos_start();
    console_start();
    ESP_LOGI(TAG, "Listo. Escribir 'ayuda' para ver los comandos.");

    int64_t last_time = 0;
    while (true) {
        msg_t m;
        if (xQueueReceive(queue, &m, pdMS_TO_TICKS(10)) == pdTRUE) {
            handle(&m);
            free(m.data);
        }
        stm32_poll();
        updater_poll();
        has_bridge_tick(millis());
        has_bridge_set_link(net_wifi_up(), net_mqtt_up());
        // La hora se repite cada hora una vez que se tiene.
        if (time(NULL) > 1700000000 && millis() - last_time >= 3600000) {
            last_time = millis();
            has_bridge_set_time((int64_t)time(NULL), TZ_MIN);
        }
    }
}
