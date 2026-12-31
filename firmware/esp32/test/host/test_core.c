// Tests en la PC del protocolo, el puente y el STM32 simulado (ver run.ps1).
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "has_bridge.h"
#include "has_proto.h"
#include "has_sim.h"

static int failures, checks;
#define CHECK(c)                                                  \
    do {                                                          \
        checks++;                                                 \
        if (!(c)) {                                               \
            failures++;                                           \
            printf("FALLA linea %d: %s\n", __LINE__, #c);         \
        }                                                         \
    } while (0)

// Último mensaje de cada tema publicado.
static struct { char topic[32], payload[HAS_LINE_MAX]; int qos; bool retain; } pub[16];
static int npub, notified, urgent_notified;
static char last_to_stm32[HAS_LINE_MAX];
static int64_t now_ms;
static bool loop_sim = true;

static void publish(const char *topic, const char *payload, int qos, bool retain)
{
    int i = 0;
    while (i < npub && strcmp(pub[i].topic, topic)) i++;
    if (i == npub) npub++;
    snprintf(pub[i].topic, sizeof(pub[i].topic), "%s", topic);
    snprintf(pub[i].payload, sizeof(pub[i].payload), "%s", payload);
    pub[i].qos = qos;
    pub[i].retain = retain;
}

static const char *got(const char *topic)
{
    for (int i = 0; i < npub; i++) {
        if (!strcmp(pub[i].topic, topic)) return pub[i].payload;
    }
    return "";
}

static void to_stm32(const char *line)
{
    snprintf(last_to_stm32, sizeof(last_to_stm32), "%s", line);
    if (!loop_sim) return;
    char copy[HAS_LINE_MAX];
    snprintf(copy, sizeof(copy), "%s", line);
    has_sim_rx(copy);
}

static void notify(const char *msg, bool urgent)
{
    (void)msg;
    notified++;
    urgent_notified += urgent;
}

static void from_sim(const char *line, void *ctx)
{
    (void)ctx;
    char copy[HAS_LINE_MAX];
    snprintf(copy, sizeof(copy), "%s", line);
    CHECK(has_bridge_from_stm32(copy, now_ms));
}

static void run(int seconds)
{
    for (int i = 0; i < seconds; i++) {
        now_ms += 1000;
        has_sim_step(1);
        has_bridge_tick(now_ms);
    }
}

static void cmd(const char *json)
{
    CHECK(has_bridge_from_mqtt(json, (int)strlen(json)));
}

static void reset(void)
{
    static const has_bridge_io_t io = {publish, to_stm32, notify};
    npub = notified = urgent_notified = 0;
    loop_sim = true;
    has_bridge_init(&io, true);
    has_sim_init(from_sim, NULL);
}

static bool has(const char *topic, const char *text) { return strstr(got(topic), text) != NULL; }

static void test_frames(void)
{
    char line[64];
    CHECK(has_crc16("123456789", 9) == 0x29B1);
    CHECK(has_frame_encode(line, sizeof(line), "hola", "{}") > 0);
    CHECK(has_frame_check(line));
    CHECK(!strcmp(line, "{\"t\":\"hola\",\"d\":{}}"));
    has_frame_encode(line, sizeof(line), "hola", "{}");
    line[2] = 'x';
    CHECK(!has_frame_check(line));
    char sin_crc[] = "{\"t\":\"hola\"}";
    CHECK(!has_frame_check(sin_crc));
    char corto[10];
    CHECK(has_frame_encode(corto, sizeof(corto), "hola", "{}") == -1);
}

static void test_bridge(void)
{
    reset();
    CHECK(!strcmp(has_bridge_state(), "offline"));
    char basura[] = "cualquier cosa";
    CHECK(!has_bridge_from_stm32(basura, 0));
    CHECK(!has_bridge_from_mqtt("no es json", 10));
    run(2);
    CHECK(!strcmp(got("has/estado"), "simulado"));
    CHECK(has("has/sensores", "\"ph\":"));
    CHECK(has("has/actuadores", "\"modo\":\"auto\""));
    now_ms += HAS_STM32_TIMEOUT_MS + 1;
    has_bridge_tick(now_ms);
    CHECK(!strcmp(got("has/estado"), "offline"));
    loop_sim = false;
    has_bridge_set_time(1800000000, -180);
    CHECK(strstr(last_to_stm32, "\"epoch\":1800000000,\"tz_min\":-180"));
}

static void test_announce(void)
{
    reset();
    has_bridge_set_link(true, true);  // al conectar el broker se pide todo
    CHECK(has("has/ajustes", "\"ec_min\":1"));
    CHECK(has("has/calibracion", "\"fase\":\"inactiva\""));
    CHECK(has("has/dosis", "\"nut_a\":4"));  // sin hora: la mitad
    for (int i = 0; i < npub; i++) {
        if (!strcmp(pub[i].topic, "has/dosis")) CHECK(pub[i].retain && pub[i].qos == 1);
    }
    has_bridge_set_time(1800000000, -180);
    CHECK(has("has/dosis", "\"max\":{\"nut_a\":8"));
}

static void test_manual_and_faults(void)
{
    reset();
    run(3);
    cmd("{\"carga\":\"fan\",\"on\":true}");
    CHECK(has("has/eventos", "Rechazado"));
    cmd("{\"modo\":\"manual\"}");
    cmd("{\"carga\":\"fan\",\"on\":true}");
    run(2);
    CHECK(has("has/actuadores", "\"fan\":\"on\""));
    cmd("{\"sim\":{\"falla\":\"circ\"}}");
    run(2);
    CHECK(has("has/actuadores", "\"circ\":\"falla\""));
    CHECK(urgent_notified == 1);
    cmd("{\"carga\":\"nut_a\",\"on\":true}");
    CHECK(has("has/eventos", "modo Seguro"));
    cmd("{\"sim\":{\"limpiar\":true}}");
    cmd("{\"reset\":\"circ\"}");
    CHECK(has("has/actuadores", "\"circ\":\"off\""));
}

static void test_tank_empty(void)
{
    reset();
    run(5);
    CHECK(has("has/actuadores", "\"circ\":\"on\""));
    cmd("{\"sim\":{\"nivel\":0}}");
    run(3);
    CHECK(has("has/actuadores", "\"circ\":\"off\""));
    CHECK(urgent_notified == 1);
}

static void test_safe_mode(void)
{
    reset();
    run(5);
    cmd("{\"sim\":{\"falla\":\"circ\"}}");
    run(2);
    CHECK(has("has/actuadores", "\"modo\":\"seguro\",\"causa\":\"circulacion\""));
    CHECK(urgent_notified == 1);
    cmd("{\"modo\":\"manual\"}");
    CHECK(has("has/eventos", "modo Seguro"));
    cmd("{\"rearme\":true}");
    CHECK(has("has/eventos", "la causa sigue presente"));
    cmd("{\"sim\":{\"limpiar\":true}}");
    cmd("{\"rearme\":true}");
    run(3);
    CHECK(has("has/actuadores", "\"modo\":\"auto\""));
    CHECK(has("has/actuadores", "\"circ\":\"on\""));
}

static void test_profile(void)
{
    reset();
    has_bridge_set_link(true, true);
    CHECK(has("has/perfil", "\"nombre\":\"lechuga\""));
    const char *basil = "{\"perfil\":{\"nombre\":\"albahaca\",\"inicio_dia\":\"06:00\",\"luz_modo\":\"mixto\","
        "\"luz_on\":\"06:00\",\"luz_off\":\"22:00\",\"horas_luz\":16,\"luz_umbral\":5,\"ph_min\":5.5,"
        "\"ph_max\":6.5,\"ec_min\":1,\"ec_max\":1.6,\"fan_t_on\":30,\"fan_t_off\":27,\"fan_h_on\":70,"
        "\"fan_h_off\":60,\"agua_min\":20,\"agua_max\":25}}";
    cmd("{\"sim\":{\"encoder\":true}}");
    cmd(basil);
    CHECK(has("has/eventos", "encoder"));
    CHECK(has("has/equipo", "\"encoder\":true"));
    CHECK(has("has/perfil", "lechuga"));
    cmd("{\"sim\":{\"encoder\":false}}");
    cmd(basil);
    CHECK(has("has/perfil", "albahaca"));
    cmd("{\"perfil\":{\"nombre\":\"incompleto\"}}");
    CHECK(has("has/eventos", "fuera de rango"));
    CHECK(has("has/perfil", "albahaca"));
}

static void test_manual_timeout(void)
{
    reset();
    cmd("{\"modo\":\"manual\"}");
    run(899);
    CHECK(has("has/actuadores", "\"modo\":\"manual\""));
    run(2);
    CHECK(has("has/actuadores", "\"modo\":\"auto\""));
    CHECK(notified == 1 && urgent_notified == 0);
}

static void test_dosing_and_calibration(void)
{
    reset();
    has_bridge_set_link(true, true);
    cmd("{\"sim\":{\"ph_alto\":true}}");
    run(3);
    CHECK(has("has/dosis", "\"ph_down\":1"));
    cmd("{\"cal\":\"iniciar\",\"sensor\":\"ph\"}");
    run(1);
    CHECK(has("has/calibracion", "\"fase\":\"medir\""));
    CHECK(!has("has/sensores", "\"ph\":"));
    for (int paso = 0; paso < 2; paso++) {
        run(12);
        cmd("{\"cal\":\"capturar\"}");
    }
    CHECK(has("has/calibracion", "\"ok\":true"));
    cmd("{\"cal\":\"guardar\"}");
    cmd("{\"cal\":\"terminar\"}");
    CHECK(has("has/calibracion", "\"fase\":\"inactiva\""));
}

int main(void)
{
    test_frames();
    test_bridge();
    test_announce();
    test_manual_and_faults();
    test_tank_empty();
    test_safe_mode();
    test_profile();
    test_manual_timeout();
    test_dosing_and_calibration();
    printf("%d verificaciones, %d fallas\n", checks, failures);
    return failures != 0;
}
