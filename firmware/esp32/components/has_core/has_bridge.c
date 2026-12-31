#include "has_bridge.h"
#include "has_proto.h"

#include <stdio.h>
#include <string.h>

#include "cJSON.h"

static struct {
    has_bridge_io_t io;
    bool simulated, alive, wifi, mqtt;
    int64_t last_rx, epoch, epoch_ms, now_ms;
    int tz_min;
    uint32_t dropped;
} b;

static void send_to_stm32(const char *type, const char *data)
{
    char line[HAS_LINE_MAX];
    if (has_frame_encode(line, sizeof(line), type, data) > 0) {
        b.io.to_stm32(line);
    }
}

static void send_link(void)
{
    char d[48];
    snprintf(d, sizeof(d), "{\"wifi\":%s,\"mqtt\":%s}", b.wifi ? "true" : "false", b.mqtt ? "true" : "false");
    send_to_stm32("enlace", d);
}

static void send_time(void)
{
    if (!b.epoch) return;
    char d[64];
    snprintf(d, sizeof(d), "{\"epoch\":%lld,\"tz_min\":%d}",
             (long long)(b.epoch + (b.now_ms - b.epoch_ms) / 1000), b.tz_min);
    send_to_stm32("hora", d);
}

const char *has_bridge_state(void)
{
    if (!b.alive) return "offline";
    return b.simulated ? "simulado" : "online";
}

static void publish_state(void)
{
    b.io.publish("has/estado", has_bridge_state(), 1, true);
}

void has_bridge_init(const has_bridge_io_t *io, bool simulated)
{
    memset(&b, 0, sizeof(b));
    b.io = *io;
    b.simulated = simulated;
}

bool has_bridge_from_stm32(char *line, int64_t now_ms)
{
    b.now_ms = now_ms;
    cJSON *msg = has_frame_check(line) ? cJSON_Parse(line) : NULL;
    const cJSON *t = cJSON_GetObjectItemCaseSensitive(msg, "t");
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(msg, "d");
    bool ok = false;
    if (cJSON_IsString(t) && cJSON_IsObject(d)) {
        const has_topic_t *topic = has_topic_find(t->valuestring);
        if (topic) {
            char name[32];
            char *payload = cJSON_PrintUnformatted(d);
            snprintf(name, sizeof(name), "has/%s", topic->type);
            if (payload) b.io.publish(name, payload, topic->qos, topic->retain);
            cJSON_free(payload);
            ok = true;
        } else if (!strcmp(t->valuestring, "aviso")) {
            const cJSON *text = cJSON_GetObjectItemCaseSensitive(d, "msg");
            if (cJSON_IsString(text)) {
                b.io.notify(text->valuestring, cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(d, "urgente")));
                ok = true;
            }
        } else if (!strcmp(t->valuestring, "hola")) {
            send_time();
            send_link();
            ok = true;
        }
    }
    cJSON_Delete(msg);
    if (!ok) {
        b.dropped++;
        return false;
    }
    b.last_rx = now_ms;
    if (!b.alive) {
        b.alive = true;
        publish_state();
    }
    return true;
}

bool has_bridge_from_mqtt(const char *payload, int len)
{
    cJSON *cmd = cJSON_ParseWithLength(payload, len);
    char *data = cJSON_IsObject(cmd) ? cJSON_PrintUnformatted(cmd) : NULL;
    if (data) send_to_stm32("cmd", data);
    bool ok = data != NULL;
    cJSON_free(data);
    cJSON_Delete(cmd);
    return ok;
}

void has_bridge_set_link(bool wifi, bool mqtt)
{
    bool connected = mqtt && !b.mqtt;
    if (wifi == b.wifi && mqtt == b.mqtt) return;
    b.wifi = wifi;
    b.mqtt = mqtt;
    send_link();
    if (connected) has_bridge_resync();
}

void has_bridge_resync(void)
{
    publish_state();
    send_to_stm32("pedir", "{}");
}

void has_bridge_set_time(int64_t epoch_utc, int tz_min)
{
    b.epoch = epoch_utc;
    b.epoch_ms = b.now_ms;
    b.tz_min = tz_min;
    send_time();
}

void has_bridge_tick(int64_t now_ms)
{
    b.now_ms = now_ms;
    if (b.alive && now_ms - b.last_rx > HAS_STM32_TIMEOUT_MS) {
        b.alive = false;
        publish_state();
    }
}

uint32_t has_bridge_dropped(void)
{
    return b.dropped;
}
