// Tests en la PC del protocolo, el puente y el STM32 simulado (ver run.ps1).
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "has_boot.h"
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
// Envíos de has/eventos, último número de mensaje y estado del enlace.
static int nevents, last_id, event_id;
static bool offline;
static char last_to_stm32[HAS_LINE_MAX];
static int64_t now_ms;
static bool loop_sim = true;

static int publish(const char *topic, const char *payload, int qos, bool retain)
{
    if (offline) return -1;
    if (!strcmp(topic, "has/eventos")) nevents++;
    int i = 0;
    while (i < npub && strcmp(pub[i].topic, topic)) i++;
    if (i == npub) npub++;
    snprintf(pub[i].topic, sizeof(pub[i].topic), "%s", topic);
    snprintf(pub[i].payload, sizeof(pub[i].payload), "%s", payload);
    pub[i].qos = qos;
    pub[i].retain = retain;
    if (!strcmp(topic, "has/eventos")) event_id = last_id + 1;
    return ++last_id;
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
    nevents = 0;
    offline = false;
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

// Un evento del STM32, como lo manda por UART.
static void event(const char *msg)
{
    char data[400], line[HAS_LINE_MAX];
    snprintf(data, sizeof(data), "{\"hora\":\"10:00\",\"msg\":\"%s\"}", msg);
    has_frame_encode(line, sizeof(line), "eventos", data);
    CHECK(has_bridge_from_stm32(line, now_ms));
}

static void test_pending(void)
{
    reset();
    loop_sim = false;
    has_bridge_set_link(true, true);
    event("con enlace");
    CHECK(has_bridge_pending() == 1);
    has_bridge_published(event_id);  // el broker lo confirmó
    CHECK(has_bridge_pending() == 0);

    offline = true;
    has_bridge_set_link(false, false);
    event("durante el corte 1");
    event("durante el corte 2");
    CHECK(has_bridge_pending() == 2);
    offline = false;
    nevents = 0;
    has_bridge_set_link(true, true);
    CHECK(nevents == 2);
    CHECK(has("has/eventos", "durante el corte 2"));  // en orden
    has_bridge_published(-1);
    has_bridge_published(event_id - 1);
    CHECK(has_bridge_pending() == 1);
    has_bridge_published(event_id);
    CHECK(has_bridge_pending() == 0);

    // Enviado sin confirmación y se corta: se repite al reconectar.
    event("sin confirmar");
    has_bridge_set_link(true, false);
    nevents = 0;
    has_bridge_set_link(true, true);
    CHECK(nevents == 1);
    has_bridge_published(event_id);

    // Cola llena: se descarta lo más viejo.
    offline = true;
    has_bridge_set_link(false, false);
    for (int i = 0; i < HAS_PENDING_MAX + 3; i++) {
        char msg[16];
        snprintf(msg, sizeof(msg), "n%d", i);
        event(msg);
    }
    CHECK(has_bridge_pending() == HAS_PENDING_MAX);
    offline = false;
    nevents = 0;
    has_bridge_set_link(true, true);
    CHECK(nevents == HAS_PENDING_MAX);

    // Lo retenido y las mediciones no se guardan; lo que no entra, tampoco.
    reset();
    run(3);
    CHECK(has_bridge_pending() == nevents);
    int antes = has_bridge_pending();
    char largo[HAS_PENDING_PAYLOAD + 1];
    memset(largo, 'x', HAS_PENDING_PAYLOAD);
    largo[HAS_PENDING_PAYLOAD] = '\0';
    loop_sim = false;
    event(largo);
    CHECK(has_bridge_pending() == antes);
}

// Pide un día entero bloque por bloque y devuelve cuántas líneas llegaron.
static int download(const char *dia, const char *tipo, int *blocks)
{
    int total = 0, fin = 0;
    for (*blocks = 0; !fin && *blocks < 200; (*blocks)++) {
        char json[128], echo[32];
        snprintf(json, sizeof(json), "{\"registro\":{\"dia\":\"%s\",\"tipo\":\"%s\",\"desde\":%d}}", dia, tipo, total);
        npub = 0;
        cmd(json);
        snprintf(echo, sizeof(echo), "\"desde\":%d,", total);
        const char *r = got("has/registro");
        if (!strstr(r, echo)) return -1;
        // Cada línea es un texto que empieza con "HH:MM;.
        for (const char *p = r; (p = strchr(p, '"')); p++) {
            if (p[1] >= '0' && p[1] <= '2' && p[3] == ':' && p[6] == ';') total++;
        }
        fin = strstr(r, "\"fin\":true") != NULL;
    }
    return total;
}

static void test_records(void)
{
    reset();
    int blocks;
    CHECK(download("2027-01-15", "datos", &blocks) == 0);  // sin hora no hay registros
    cmd("{\"registro\":{\"tipo\":\"rango\"}}");
    CHECK(has("has/registro", "\"primero\":\"\""));
    has_bridge_set_time(1800000000, -180);  // 2027-01-15 05:00 local
    cmd("{\"registro\":{\"tipo\":\"rango\"}}");
    CHECK(has("has/registro", "\"primero\":\"2026-12-17\",\"ultimo\":\"2027-01-15\""));
    CHECK(download("2027-01-14", "datos", &blocks) == 1440);
    CHECK(blocks > 1 && blocks < 100);
    CHECK(download("2027-01-15", "datos", &blocks) == 5 * 60 + 1);  // hoy, hasta ahora
    CHECK(download("2027-01-16", "datos", &blocks) == 0);
    CHECK(download("2026-01-01", "datos", &blocks) == 0);
    CHECK(download("2027-01-14", "eventos", &blocks) == 6);
    CHECK(has_bridge_pending() == nevents);  // los bloques no se guardan como alarmas
    npub = 0;
    cmd("{\"registro\":{\"dia\":\"ayer\",\"tipo\":\"datos\",\"desde\":0}}");
    CHECK(!strcmp(got("has/registro"), ""));
}

// Bootloader falso: guarda la "flash" y responde como el de la AN3155.
static struct {
    uint8_t flash[HAS_BOOT_MAX_IMAGE], image[70000], out[300];
    size_t n_out;
    int state, cmd, erased, fail_write, corrupt, percent, pid;
    uint32_t addr;
} boot;

static void reply(const uint8_t *d, size_t n) { memcpy(boot.out + boot.n_out, d, n); boot.n_out += n; }
static void ack(void) { reply((const uint8_t[]){0x79}, 1); }

static void boot_write(const uint8_t *d, size_t n, void *ctx)
{
    if (boot.state == 0 && n == 1 && d[0] == 0x7F) { ack(); return; }
    if (boot.state == 0) {
        boot.cmd = d[0];
        ack();
        if (boot.cmd == 0x02) { reply((const uint8_t[]){1, (uint8_t)(boot.pid >> 8), (uint8_t)boot.pid}, 3); ack(); }
        else boot.state = 1;
    } else if (boot.state == 1 && boot.cmd == 0x44) {
        boot.erased = d[1] + 1;
        memset(boot.flash, 0xFF, sizeof(boot.flash));
        ack();
        boot.state = 0;
    } else if (boot.state == 1) {
        boot.addr = (uint32_t)d[0] << 24 | d[1] << 16 | d[2] << 8 | d[3];
        ack();
        boot.state = 2;
    } else if (boot.cmd == 0x31) {
        uint8_t x = 0;
        for (size_t i = 0; i < n; i++) x ^= d[i];
        CHECK(x == 0 && n == (size_t)d[0] + 3);
        if (boot.fail_write) reply((const uint8_t[]){0x1F}, 1);
        else { memcpy(boot.flash + boot.addr - HAS_BOOT_BASE, d + 1, d[0] + 1); ack(); }
        boot.state = 0;
    } else {
        ack();
        reply(boot.flash + boot.addr - HAS_BOOT_BASE, d[0] + 1);
        if (boot.corrupt) boot.out[boot.n_out - 1] ^= 1;
        boot.state = 0;
    }
}

static size_t boot_read(uint8_t *d, size_t n, int ms, void *ctx)
{
    if (n > boot.n_out) n = boot.n_out;
    memcpy(d, boot.out, n);
    memmove(boot.out, boot.out + n, boot.n_out -= n);
    return n;
}

static bool boot_image(size_t off, uint8_t *d, size_t n, void *ctx) { memcpy(d, boot.image + off, n); return true; }
static void boot_progress(const char *phase, int percent, void *ctx) { boot.percent = percent; }

static const char *flash_with(size_t size, int pid, int fail_write, int corrupt)
{
    static const has_boot_io_t io = {boot_write, boot_read, boot_image, boot_progress, NULL};
    boot.n_out = boot.state = boot.erased = 0;
    boot.pid = pid;
    boot.fail_write = fail_write;
    boot.corrupt = corrupt;
    return has_boot_flash(&io, size);
}

static void test_boot(void)
{
    CHECK(has_boot_sectors(1) == 1 && has_boot_sectors(16385) == 2 && has_boot_sectors(70000) == 5);
    CHECK(has_boot_sectors(HAS_BOOT_MAX_IMAGE) == 7);  // el sector 7 nunca se borra
    for (size_t i = 0; i < sizeof(boot.image); i++) boot.image[i] = (uint8_t)(i * 31 + i / 251);
    CHECK(flash_with(1000, 0x433, 0, 0) != NULL);  // no es un firmware
    memcpy(boot.image, (const uint8_t[]){0x00, 0x80, 0x01, 0x20, 0xC1, 0x01, 0x00, 0x08}, 8);
    CHECK(flash_with(sizeof(boot.image) - 3, 0x433, 0, 0) == NULL);
    CHECK(boot.erased == 5 && boot.percent == 100);
    CHECK(!memcmp(boot.flash, boot.image, sizeof(boot.image) - 3));
    CHECK(flash_with(1000, 0x413, 0, 0) != NULL);  // otro chip
    CHECK(boot.erased == 0);
    CHECK(flash_with(1000, 0x433, 1, 0) != NULL);
    CHECK(flash_with(1000, 0x433, 0, 1) != NULL);
    CHECK(flash_with(HAS_BOOT_MAX_IMAGE + 1, 0x433, 0, 0) != NULL);

    // Desde Automático se prepara solo, apaga las cargas y no las vuelve a prender.
    reset();
    cmd("{\"actualizar\":true}");
    CHECK(has("has/actualizacion", "\"lista\":true"));
    CHECK(has("has/actuadores", "\"circ\":\"off\""));
    run(10);
    CHECK(has("has/actuadores", "\"circ\":\"off\""));
    run(30);  // no hubo reinicio: retoma
    CHECK(has("has/actuadores", "\"circ\":\"on\""));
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
    test_pending();
    test_records();
    test_boot();
    printf("%d verificaciones, %d fallas\n", checks, failures);
    return failures != 0;
}
