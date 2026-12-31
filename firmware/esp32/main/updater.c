#include "updater.h"

#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/usb_serial_jtag.h"
#include "esp_log.h"
#include "esp_partition.h"
#include "esp_rom_crc.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mbedtls/base64.h"

#include "app.h"
#include "has_boot.h"
#include "has_bridge.h"

#define CHUNK_MAX 600
#define READY_TIMEOUT_MS 5000

static const char *TAG = "actualizar";
static const esp_partition_t *part;
static size_t size, received;
static uint32_t crc_expected, crc;
static bool complete, start;
static int64_t ready_until;  // > 0: esperando que el STM32 confirme
static char *result;         // "ok" o "error" todavía sin enviar

// El resultado final no se puede perder: si no hay broker, sale al reconectar.
static void send_result(void)
{
    if (result && net_publish("has/actualizacion", result, 1, false) > 0) {
        cJSON_free(result);
        result = NULL;
    }
}

static void report(const char *phase, int percent, const char *msg)
{
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "fase", phase);
    if (percent >= 0) cJSON_AddNumberToObject(d, "p", percent);
    if (!strcmp(phase, "subiendo")) cJSON_AddNumberToObject(d, "off", received);
    if (msg) cJSON_AddStringToObject(d, "msg", msg);
    char *text = cJSON_PrintUnformatted(d);
    cJSON_Delete(d);
    if (!strcmp(phase, "ok") || !strcmp(phase, "error")) {
        cJSON_free(result);
        result = text;
        send_result();
        return;
    }
    if (text) net_publish("has/actualizacion", text, 0, false);
    cJSON_free(text);
}

static void fail(const char *msg)
{
    ESP_LOGE(TAG, "%s", msg);
    report("error", -1, msg);
}

static void begin(const cJSON *d)
{
    const cJSON *n = cJSON_GetObjectItemCaseSensitive(d, "size");
    const cJSON *c = cJSON_GetObjectItemCaseSensitive(d, "crc");
    complete = start = false;
    ready_until = 0;
    size = 0;
    cJSON_free(result);  // de un intento anterior
    result = NULL;
    if (!cJSON_IsNumber(n) || !cJSON_IsNumber(c) || n->valuedouble < 8 || n->valuedouble > HAS_BOOT_MAX_IMAGE) {
        fail("Tamaño de firmware inválido");
        return;
    }
    part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, 0x40, "stm32fw");
    size_t erase = ((size_t)n->valuedouble + 4095) & ~4095u;
    if (!part || esp_partition_erase_range(part, 0, erase) != ESP_OK) {
        fail("No se pudo preparar la memoria del ESP32");
        return;
    }
    size = (size_t)n->valuedouble;
    crc_expected = (uint32_t)c->valuedouble;
    received = 0;
    crc = 0;
    report("subiendo", 0, NULL);
}

static void chunk(const cJSON *off, const cJSON *data)
{
    if (!size || complete) return;
    // Un pedazo repetido o salteado: se contesta por dónde va.
    if (!cJSON_IsNumber(off) || (size_t)off->valuedouble != received) {
        report("subiendo", (int)(received * 100 / size), NULL);
        return;
    }
    static uint8_t raw[CHUNK_MAX];
    size_t len = 0;
    if (mbedtls_base64_decode(raw, sizeof(raw), &len, (const unsigned char *)data->valuestring,
                              strlen(data->valuestring)) || !len || received + len > size ||
        esp_partition_write(part, received, raw, len) != ESP_OK) {
        fail("Pedazo de archivo inválido");
        size = 0;
        return;
    }
    crc = esp_rom_crc32_le(crc, raw, len);
    received += len;
    if (received < size) {
        report("subiendo", (int)(received * 100 / size), NULL);
    } else if (crc != crc_expected) {
        size = 0;
        fail("El archivo llegó mal (CRC)");
    } else {
        complete = true;
        report("listo", -1, NULL);
    }
}

void updater_command(const cJSON *fw)
{
    const cJSON *first = cJSON_GetObjectItemCaseSensitive(fw, "inicio");
    const cJSON *data = cJSON_GetObjectItemCaseSensitive(fw, "data");
    if (first) {
        begin(first);
    } else if (cJSON_IsString(data)) {
        chunk(cJSON_GetObjectItemCaseSensitive(fw, "off"), data);
    } else if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(fw, "grabar"))) {
        if (!complete) {
            fail("No hay un archivo completo para grabar");
        } else if (!strcmp(has_bridge_state(), "offline")) {
            start = true;  // firmware roto o sin grabar: no hay a quién preguntar
        } else {
            ready_until = esp_timer_get_time() / 1000 + READY_TIMEOUT_MS;
            static const char ask[] = "{\"actualizar\":true}";
            has_bridge_from_mqtt(ask, sizeof(ask) - 1);
            report("preparando", -1, NULL);
        }
    } else if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(fw, "cancelar"))) {
        size = 0;
        complete = start = false;
        ready_until = 0;
    }
}

void updater_stm32_reply(const char *payload)
{
    if (!ready_until) return;
    ready_until = 0;
    cJSON *d = cJSON_Parse(payload);
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(d, "lista"))) {
        start = true;
    } else {
        const cJSON *why = cJSON_GetObjectItemCaseSensitive(d, "motivo");
        fail(cJSON_IsString(why) ? why->valuestring : "El STM32 no puede actualizarse ahora");
    }
    cJSON_Delete(d);
}

#if CONFIG_HAS_LINK_INTERNO

static void flash(void) { fail("Con el simulador interno no hay qué grabar"); }

#else

#if CONFIG_HAS_LINK_UART

static void link_write(const uint8_t *data, size_t len, void *ctx)
{
    uart_write_bytes(CONFIG_HAS_UART_NUM, data, len);
}

static size_t link_read(uint8_t *data, size_t len, int timeout_ms, void *ctx)
{
    int got = uart_read_bytes(CONFIG_HAS_UART_NUM, data, len, pdMS_TO_TICKS(timeout_ms));
    return got > 0 ? (size_t)got : 0;
}

static void reset_stm32(int boot0)
{
    gpio_set_level(CONFIG_HAS_BOOT0, boot0);
    gpio_set_level(CONFIG_HAS_NRST, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(CONFIG_HAS_NRST, 1);
    vTaskDelay(pdMS_TO_TICKS(200));
}

static void enter_bootloader(void)
{
    gpio_set_direction(CONFIG_HAS_BOOT0, GPIO_MODE_OUTPUT);
    gpio_set_level(CONFIG_HAS_NRST, 1);
    gpio_set_direction(CONFIG_HAS_NRST, GPIO_MODE_OUTPUT_OD);
    uart_set_parity(CONFIG_HAS_UART_NUM, UART_PARITY_EVEN);  // el bootloader usa 8E1
    reset_stm32(1);
    uart_flush_input(CONFIG_HAS_UART_NUM);
}

static void leave_bootloader(void)
{
    uart_set_parity(CONFIG_HAS_UART_NUM, UART_PARITY_DISABLE);
    reset_stm32(0);
}

#else  // USB: la PC imita el bootloader y no hay pines que mover

static void link_write(const uint8_t *data, size_t len, void *ctx)
{
    usb_serial_jtag_write_bytes(data, len, pdMS_TO_TICKS(1000));
}

static size_t link_read(uint8_t *data, size_t len, int timeout_ms, void *ctx)
{
    return console_read_binary(data, len, timeout_ms);
}

static void say(const char *text) { link_write((const uint8_t *)text, strlen(text), NULL); }

static void enter_bootloader(void)
{
    // Los mensajes del ESP32 van por el mismo puerto: se callan mientras tanto.
    fflush(stdout);
    esp_log_level_set("*", ESP_LOG_NONE);
    console_binary(true);
    say("\n@BOOT entrar\n");
    vTaskDelay(pdMS_TO_TICKS(500));
}

static void leave_bootloader(void)
{
    say("\n@BOOT salir\n");
    console_binary(false);
    esp_log_level_set("*", ESP_LOG_INFO);
}

#endif

static bool image(size_t offset, uint8_t *data, size_t len, void *ctx)
{
    return esp_partition_read(part, offset, data, len) == ESP_OK;
}

static void progress(const char *phase, int percent, void *ctx) { report(phase, percent, NULL); }

static void flash(void)
{
    static const has_boot_io_t io = {link_write, link_read, image, progress, NULL};
    ESP_LOGW(TAG, "Grabando %u bytes en el STM32", (unsigned)size);
    app_pause_usb_mirror();
    enter_bootloader();
    const char *error = has_boot_flash(&io, size);
    leave_bootloader();
    if (error) {
        fail(error);
    } else {
        ESP_LOGW(TAG, "STM32 actualizado");
        report("ok", 100, NULL);
    }
}

#endif

void updater_poll(void)
{
    send_result();
    if (ready_until && esp_timer_get_time() / 1000 > ready_until) {
        ready_until = 0;
        fail("El STM32 no contestó");
    }
    if (start) {
        start = false;
        flash();  // el archivo queda: si falla se puede volver a intentar
    }
}
