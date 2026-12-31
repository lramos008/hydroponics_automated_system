// WiFi, hora por SNTP y MQTT. La configuración queda en NVS (ver console.c).
#include <stdio.h>
#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "mqtt_client.h"
#include "nvs.h"

#include "app.h"
#include "has_proto.h"

static const char *TAG = "red";
static volatile bool wifi_up, mqtt_up;
static bool have_ssid;
static esp_mqtt_client_handle_t client;
static esp_timer_handle_t retry;
// El broker se cambia desde la consola mientras la tarea principal publica.
static SemaphoreHandle_t client_lock;

void config_load(const char *key, char *out, size_t size)
{
    nvs_handle_t h;
    out[0] = '\0';
    if (nvs_open("has", NVS_READONLY, &h) != ESP_OK) return;
    size_t len = size;
    if (nvs_get_str(h, key, out, &len) != ESP_OK) out[0] = '\0';
    nvs_close(h);
}

void config_save(const char *key, const char *value)
{
    nvs_handle_t h;
    ESP_ERROR_CHECK(nvs_open("has", NVS_READWRITE, &h));
    ESP_ERROR_CHECK(nvs_set_str(h, key, value));
    ESP_ERROR_CHECK(nvs_commit(h));
    nvs_close(h);
}

static void reconnect(void *arg)
{
    if (have_ssid && !wifi_up) esp_wifi_connect();
}

static void on_wifi(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        reconnect(NULL);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_up = false;
        const wifi_event_sta_disconnected_t *d = data;
        ESP_LOGE(TAG, "WiFi sin conexión con '%.*s' (motivo %d)", d->ssid_len, (const char *)d->ssid, d->reason);
        esp_timer_stop(retry);
        esp_timer_start_once(retry, 5 * 1000000);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        wifi_up = true;
        const ip_event_got_ip_t *ip = data;
        int rssi = 0;
        esp_wifi_sta_get_rssi(&rssi);
        ESP_LOGI(TAG, "WiFi conectado, IP " IPSTR ", señal %d dBm", IP2STR(&ip->ip_info.ip), rssi);
    }
}

static void on_time(struct timeval *tv)
{
    app_post(MSG_TIME, NULL, 0);
}

static void on_mqtt(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t e = data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        esp_mqtt_client_subscribe(client, "has/cmd", 1);
        mqtt_up = true;
        ESP_LOGI(TAG, "Broker conectado");
        break;
    case MQTT_EVENT_DISCONNECTED:
        mqtt_up = false;
        break;
    case MQTT_EVENT_PUBLISHED: {
        char id[12];
        int len = snprintf(id, sizeof(id), "%d", e->msg_id);
        app_post(MSG_MQTT_ACK, id, len);
        break;
    }
    case MQTT_EVENT_DATA:
        // Un comando retenido es viejo; uno partido en varios eventos es demasiado largo.
        if (!e->retain && e->data_len == e->total_data_len && e->data_len < HAS_LINE_MAX - 32 &&
            e->topic_len == 7 && !memcmp(e->topic, "has/cmd", 7)) {
            app_post(MSG_MQTT_CMD, e->data, e->data_len);
        }
        break;
    default:
        break;
    }
}

static void start_mqtt(void)
{
    static char uri[128], user[64], pass[64];
    config_load("uri", uri, sizeof(uri));
    config_load("muser", user, sizeof(user));
    config_load("mpass", pass, sizeof(pass));
    xSemaphoreTake(client_lock, portMAX_DELAY);
    if (client) {
        esp_mqtt_client_destroy(client);
        client = NULL;
        mqtt_up = false;
    }
    if (!uri[0]) goto done;
    const esp_mqtt_client_config_t cfg = {
        .broker.address.uri = uri,
        .credentials.username = user[0] ? user : NULL,
        .credentials.authentication.password = pass[0] ? pass : NULL,
        .session.last_will = {.topic = "has/estado", .msg = "offline", .qos = 1, .retain = 1},
        .buffer.size = HAS_LINE_MAX + 64,
    };
    client = esp_mqtt_client_init(&cfg);
    if (!client) {
        ESP_LOGE(TAG, "Dirección del broker inválida");
        goto done;
    }
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, on_mqtt, NULL);
    esp_mqtt_client_start(client);
done:
    xSemaphoreGive(client_lock);
}

static void start_wifi_config(const char *ssid, const char *pass)
{
    wifi_config_t cfg = {0};
    strncpy((char *)cfg.sta.ssid, ssid, sizeof(cfg.sta.ssid));
    strncpy((char *)cfg.sta.password, pass, sizeof(cfg.sta.password));
    have_ssid = ssid[0] != '\0';
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &cfg));
}

void net_start(void)
{
    client_lock = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    const esp_timer_create_args_t timer = {.callback = reconnect, .name = "wifi_retry"};
    ESP_ERROR_CHECK(esp_timer_create(&timer, &retry));

    const wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_wifi, NULL));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    static char ssid[33], pass[65];
    config_load("ssid", ssid, sizeof(ssid));
    config_load("pass", pass, sizeof(pass));
    start_wifi_config(ssid, pass);

    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    sntp.sync_cb = on_time;
    ESP_ERROR_CHECK(esp_netif_sntp_init(&sntp));
    ESP_ERROR_CHECK(esp_wifi_start());
    // Sin ahorro de energía: el equipo va enchufado y el modem sleep agrega demoras.
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
    start_mqtt();
}

bool net_wifi_up(void) { return wifi_up; }
bool net_mqtt_up(void) { return mqtt_up; }

int net_publish(const char *topic, const char *payload, int qos, bool retain)
{
    int msg_id = -1;
    xSemaphoreTake(client_lock, portMAX_DELAY);
    // publish y no enqueue: la librería manda un solo mensaje encolado por segundo.
    if (client && mqtt_up) msg_id = esp_mqtt_client_publish(client, topic, payload, 0, qos, retain);
    xSemaphoreGive(client_lock);
    return msg_id;
}

void net_set_wifi(const char *ssid, const char *pass)
{
    config_save("ssid", ssid);
    config_save("pass", pass);
    esp_wifi_disconnect();
    wifi_up = false;
    start_wifi_config(ssid, pass);
    esp_wifi_connect();
}

void net_set_broker(const char *uri, const char *user, const char *pass)
{
    config_save("uri", uri);
    config_save("muser", user);
    config_save("mpass", pass);
    start_mqtt();
}
