// Avisos al celular por un bot de Telegram. No dependen de la PC ni del broker.
// La clave del bot y el chat quedan en NVS (ver console.c).
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "app.h"

#define MAX_PENDING 8
#define TEXT_MAX 220
#define RETRY_MS 15000

static const char *TAG = "avisos";
// En RAM y en orden: se reintentan hasta que salen, pero se pierden con un reinicio.
static struct { uint32_t id; char text[TEXT_MAX]; } pending[MAX_PENDING];
static int count;
static uint32_t next_id;
static SemaphoreHandle_t lock;
static TaskHandle_t task;

static void drop_first(void)
{
    count--;
    memmove(&pending[0], &pending[1], count * sizeof(pending[0]));
}

void avisos_send(const char *msg, bool urgent)
{
    char when[16] = "";
    time_t now = time(NULL);
    if (now > 1700000000) {
        now += TZ_MIN * 60;
        struct tm tm;
        gmtime_r(&now, &tm);
        strftime(when, sizeof(when), " (%H:%M)", &tm);
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    if (count == MAX_PENDING) drop_first();  // se descarta lo más viejo
    pending[count].id = ++next_id;
    snprintf(pending[count].text, TEXT_MAX, "%s%.180s%s", urgent ? "🚨 URGENTE: " : "HAS: ", msg, when);
    count++;
    xSemaphoreGive(lock);
    xTaskNotifyGive(task);
}

int avisos_pending(void) { return count; }

// Devuelve el código HTTP, o -1 si no hubo respuesta. La URL lleva la clave: no se muestra.
static int post(const char *token, const char *chat, const char *text)
{
    char url[160];
    snprintf(url, sizeof(url), "https://api.telegram.org/bot%s/sendMessage", token);
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "chat_id", chat);
    cJSON_AddStringToObject(json, "text", text);
    char *body = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    const esp_http_client_config_t cfg = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .timeout_ms = 10000,
    };
    esp_http_client_handle_t http = body ? esp_http_client_init(&cfg) : NULL;
    int status = -1;
    if (http) {
        esp_http_client_set_header(http, "Content-Type", "application/json");
        esp_http_client_set_post_field(http, body, strlen(body));
        // Ante un 401 (clave mala) perform devuelve error: vale el código recibido.
        esp_http_client_perform(http);
        int code = esp_http_client_get_status_code(http);
        if (code > 0) status = code;
        esp_http_client_cleanup(http);
    }
    cJSON_free(body);
    return status;
}

static void run(void *arg)
{
    static char token[64], chat[24], text[TEXT_MAX];
    while (true) {
        ulTaskNotifyTake(pdTRUE, count ? pdMS_TO_TICKS(RETRY_MS) : portMAX_DELAY);
        while (count && net_wifi_up()) {
            xSemaphoreTake(lock, portMAX_DELAY);
            uint32_t id = pending[0].id;
            memcpy(text, pending[0].text, TEXT_MAX);
            xSemaphoreGive(lock);

            config_load("tgtoken", token, sizeof(token));
            config_load("tgchat", chat, sizeof(chat));
            if (!token[0] || !chat[0]) {
                ESP_LOGW(TAG, "Telegram sin configurar: no se envía \"%s\"", text);
            } else {
                int status = post(token, chat, text);
                if (status == 200) {
                    ESP_LOGI(TAG, "Aviso enviado");
                } else if (status >= 400 && status < 500 && status != 429) {
                    // Clave o chat mal cargados: reintentar no sirve.
                    ESP_LOGE(TAG, "Telegram rechazó el aviso (HTTP %d)", status);
                } else {
                    ESP_LOGW(TAG, "No se pudo enviar el aviso (HTTP %d), se reintenta", status);
                    break;
                }
            }
            xSemaphoreTake(lock, portMAX_DELAY);
            if (count && pending[0].id == id) drop_first();
            xSemaphoreGive(lock);
        }
    }
}

void avisos_start(void)
{
    lock = xSemaphoreCreateMutex();
    xTaskCreate(run, "avisos", 8192, NULL, 3, &task);
}
