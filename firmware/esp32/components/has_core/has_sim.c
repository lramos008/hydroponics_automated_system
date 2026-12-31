// Port a C de software/dashboard/js/sim, con las reglas de docs/system_description:
// ventilación por temperatura o humedad y, sin hora, luz en espera y
// dosificación de emergencia con la mitad del límite diario.
#include "has_sim.h"
#include "has_proto.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "cJSON.h"

#define START_S 1.0
#define DOSE_S 4.0
#define SETTLE_S 30.0
#define STABLE_S 8.0
#define CAL_TIMEOUT_S 600.0
#define IDEAL_SLOPE 59.16
#define MANUAL_TIMEOUT_S 900.0
#define UPDATE_WAIT_S 30

enum { CIRC, AIRE, LUZ, NUT_A, NUT_B, PH_DOWN, FAN, NLOADS };
enum { OFF, ARRANCANDO, ON, FALLA };
enum { CAL_INACTIVA, CAL_MEDIR, CAL_RESULTADO, CAL_VOLVER };

static const char *IDS[NLOADS] = {"circ", "aire", "luz", "nut_a", "nut_b", "ph_down", "fan"};
static const char *STATES[] = {"off", "arrancando", "on", "falla"};
static const char *PHASES[] = {"inactiva", "medir", "resultado", "volver"};
static const double NOMINAL[NLOADS] = {0.62, 0.11, 0.45, 0.42, 0.42, 0.42, 1800};

typedef struct {
    int fase, ph;  // ph: 1 = sonda de pH, 0 = EC
    int paso, saved, ok;
    double temp, raw, in_step, idle, captured[2], valor, offset;
    char last_ph[20], last_ec[20];
} cal_t;

// Perfil en uso (03_plant_presets.md).
typedef struct {
    char nombre[24], inicio_dia[6], luz_modo[12], luz_on[6], luz_off[6];
    double horas_luz, luz_umbral, ph_min, ph_max, ec_min, ec_max;
    double fan_t_on, fan_t_off, fan_h_on, fan_h_off, agua_min, agua_max;
} profile_t;

static const profile_t LECHUGA = {
    "lechuga", "06:00", "calendario", "06:00", "22:00",
    16, 5, 5.5, 6.5, 1.0, 1.4, 27, 25, 75, 65, 18, 22,
};

// Campos numéricos del perfil con su rango válido.
#define F(field, lo, hi) {#field, offsetof(profile_t, field), lo, hi}
static const struct { const char *key; size_t offset; double lo, hi; } NUMBERS[] = {
    F(horas_luz, 0, 24),   F(luz_umbral, 0, 100), F(ph_min, 4, 8),       F(ph_max, 4, 8),
    F(ec_min, 0.5, 3),     F(ec_max, 0.5, 3),     F(fan_t_on, 10, 45),   F(fan_t_off, 10, 45),
    F(fan_h_on, 20, 100),  F(fan_h_off, 20, 100), F(agua_min, 5, 35),    F(agua_max, 5, 35),
};
#undef F
#define NNUMBERS (sizeof(NUMBERS) / sizeof(NUMBERS[0]))

static struct {
    has_sim_tx_t tx;
    void *ctx;
    int manual, dirty;
    int load[NLOADS], fault[NLOADS], dose[NLOADS];
    double elapsed[NLOADS];
    profile_t p;
    const char *safe;  // causa del modo Seguro, o NULL
    int encoder, warned_ec, warned_ph, light_day;
    double idle, natural, lit_s;
    double ph, ec, t_agua, t_amb, hum, luz;
    int nivel;
    double flujo;
    double t, last_dose, quota_from;
    int64_t epoch_local;  // 0 = sin hora
    double epoch_at;      // valor de t cuando llegó la hora
    int day;
    cal_t cal;
    char version[16];
    double updating;  // segundos que quedan esperando el reinicio
} s;

// ---- salida --------------------------------------------------------------

static void send(const char *type, cJSON *data)
{
    char line[HAS_LINE_MAX];
    char *json = cJSON_PrintUnformatted(data);
    if (json && has_frame_encode(line, sizeof(line), type, json) > 0) {
        s.tx(line, s.ctx);
    }
    cJSON_free(json);
    cJSON_Delete(data);
}

static int64_t now_local(void)
{
    return s.epoch_local ? s.epoch_local + (int64_t)(s.t - s.epoch_at) : 0;
}

static void stamp(char *out, size_t size, const char *fmt)
{
    int64_t now = now_local();
    if (!now) {
        snprintf(out, size, "--:--");
        return;
    }
    time_t tt = (time_t)now;
    strftime(out, size, fmt, gmtime(&tt));
}

static void event(const char *type, const char *msg, int id)
{
    char hora[8];
    stamp(hora, sizeof(hora), "%H:%M");
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "hora", hora);
    cJSON_AddStringToObject(d, "msg", msg);
    if (id >= 0) cJSON_AddStringToObject(d, "carga", IDS[id]);
    send(type, d);
}

static void aviso(const char *msg, int urgente)
{
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "msg", msg);
    cJSON_AddBoolToObject(d, "urgente", urgente);
    send("aviso", d);
}

static void send_loads(void)
{
    s.dirty = 0;
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "modo", s.safe ? "seguro"
                                       : s.cal.fase != CAL_INACTIVA ? "calibracion"
                                       : s.manual ? "manual" : "auto");
    if (s.safe) cJSON_AddStringToObject(d, "causa", s.safe);
    cJSON *c = cJSON_AddObjectToObject(d, "cargas");
    for (int i = 0; i < NLOADS; i++) cJSON_AddStringToObject(c, IDS[i], STATES[s.load[i]]);
    send("actuadores", d);
}

static int max_dose(int id)
{
    int max = id == PH_DOWN ? 6 : 8;
    return now_local() ? max : max / 2;
}

static void send_doses(void)
{
    cJSON *d = cJSON_CreateObject();
    cJSON *hoy = cJSON_AddObjectToObject(d, "hoy");
    cJSON *max = cJSON_AddObjectToObject(d, "max");
    for (int i = NUT_A; i <= PH_DOWN; i++) {
        cJSON_AddNumberToObject(hoy, IDS[i], s.dose[i]);
        cJSON_AddNumberToObject(max, IDS[i], max_dose(i));
    }
    send("dosis", d);
}

static void send_settings(void)
{
    cJSON *d = cJSON_CreateObject();
    cJSON_AddNumberToObject(d, "ph_max", s.p.ph_max);
    cJSON_AddNumberToObject(d, "ec_min", s.p.ec_min);
    cJSON_AddStringToObject(d, "luz_on", s.p.luz_on);
    cJSON_AddStringToObject(d, "luz_off", s.p.luz_off);
    send("ajustes", d);
}

static void send_profile(void)
{
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "nombre", s.p.nombre);
    cJSON_AddStringToObject(d, "inicio_dia", s.p.inicio_dia);
    cJSON_AddStringToObject(d, "luz_modo", s.p.luz_modo);
    cJSON_AddStringToObject(d, "luz_on", s.p.luz_on);
    cJSON_AddStringToObject(d, "luz_off", s.p.luz_off);
    for (size_t i = 0; i < NNUMBERS; i++) {
        cJSON_AddNumberToObject(d, NUMBERS[i].key, *(double *)((char *)&s.p + NUMBERS[i].offset));
    }
    send("perfil", d);
    send_settings();
}

static void send_device(void)
{
    cJSON *d = cJSON_CreateObject();
    cJSON_AddBoolToObject(d, "encoder", s.encoder);
    cJSON_AddBoolToObject(d, "hora", s.epoch_local != 0);
    cJSON_AddStringToObject(d, "version", s.version);
    send("equipo", d);
}

static double round2(double v) { return round(v * 100) / 100; }
static double round3(double v) { return round(v * 1000) / 1000; }

static void send_cal(void)
{
    const cal_t *c = &s.cal;
    cJSON *d = cJSON_CreateObject();
    cJSON_AddStringToObject(d, "fase", PHASES[c->fase]);
    cJSON *u = cJSON_AddObjectToObject(d, "ultima");
    if (c->last_ph[0]) cJSON_AddStringToObject(u, "ph", c->last_ph);
    else cJSON_AddNullToObject(u, "ph");
    if (c->last_ec[0]) cJSON_AddStringToObject(u, "ec", c->last_ec);
    else cJSON_AddNullToObject(u, "ec");
    if (c->fase != CAL_INACTIVA) cJSON_AddStringToObject(d, "sensor", c->ph ? "ph" : "ec");
    if (c->fase == CAL_MEDIR) {
        cJSON_AddNumberToObject(d, "paso", c->paso);
        cJSON_AddNumberToObject(d, "crudo", round3(c->raw));
        cJSON_AddBoolToObject(d, "estable", c->in_step >= STABLE_S);
    }
    if (c->fase == CAL_RESULTADO) {
        cJSON *r = cJSON_AddObjectToObject(d, "resultado");
        cJSON_AddBoolToObject(r, "ok", c->ok);
        cJSON_AddNumberToObject(r, "valor", c->valor);
        if (!c->ph) cJSON_AddNumberToObject(r, "offset", c->offset);
    }
    if (c->fase == CAL_VOLVER) cJSON_AddBoolToObject(d, "guardado", c->saved);
    send("calibracion", d);
}

static void send_sensors(void)
{
    cJSON *d = cJSON_CreateObject();
    // La sonda que se calibra no mide el tanque: no se publica.
    int busy = s.cal.fase != CAL_INACTIVA;
    if (!(busy && s.cal.ph)) cJSON_AddNumberToObject(d, "ph", s.ph);
    if (!(busy && !s.cal.ph)) cJSON_AddNumberToObject(d, "ec", s.ec);
    cJSON_AddNumberToObject(d, "t_agua", s.t_agua);
    cJSON_AddNumberToObject(d, "t_amb", s.t_amb);
    cJSON_AddNumberToObject(d, "hum", s.hum);
    cJSON_AddNumberToObject(d, "luz", s.luz);
    cJSON_AddNumberToObject(d, "nivel", s.nivel);
    cJSON_AddNumberToObject(d, "flujo", s.flujo);
    send("sensores", d);
}

static double noise(double amp) { return ((double)rand() / RAND_MAX - 0.5) * amp; }

static void send_readings(void)
{
    cJSON *d = cJSON_CreateObject();
    for (int i = 0; i < NLOADS; i++) {
        double v = s.load[i] == ON ? NOMINAL[i] * (1 + noise(0.04)) : 0;
        cJSON_AddNumberToObject(d, IDS[i], round2(v));
    }
    send("lecturas", d);
}

static void announce(void)
{
    send_profile();
    send_device();
    send_doses();
    send_cal();
    send_loads();
    send_sensors();
    send_readings();
}

// ---- cargas y protecciones -----------------------------------------------

static int is_active(int id) { return s.load[id] == ON || s.load[id] == ARRANCANDO; }
static int is_doser(int id) { return id >= NUT_A && id <= PH_DOWN; }

static void set_load(int id, int st)
{
    if (s.load[id] == st) return;
    s.load[id] = st;
    s.elapsed[id] = 0;
    s.dirty = 1;
}

static const char *block_reason(int id)
{
    if (!is_doser(id)) return NULL;
    if (s.cal.fase != CAL_INACTIVA) return "Calibración en curso";
    if (s.load[CIRC] != ON) return "Requiere circulación funcionando";
    if (!s.nivel) return "Nivel del tanque bajo";
    if (s.dose[id] >= max_dose(id)) return "Límite diario de dosis alcanzado";
    return NULL;
}

// Único camino para encender: acá mandan las protecciones.
static const char *start_load(int id)
{
    if (s.load[id] == FALLA) return "La carga está en falla";
    if (is_active(id)) return NULL;
    if (s.safe && (id == CIRC || is_doser(id))) return "El equipo está en modo Seguro";
    if (id == CIRC && !s.nivel) return "Nivel del tanque bajo";
    const char *reason = block_reason(id);
    if (!reason) set_load(id, ARRANCANDO);
    return reason;
}

static void stop_load(int id)
{
    if (s.load[id] != FALLA) set_load(id, OFF);
}

static void fail_load(int id)
{
    set_load(id, FALLA);
    event("alarmas", id == FAN ? "Sin señal del tacómetro" : "Se ordenó arrancar y no consume", id);
}

static void supervise(double dt)
{
    for (int id = 0; id < NLOADS; id++) {
        s.elapsed[id] += dt;
        if (s.load[id] == ON && s.fault[id]) {
            fail_load(id);
        } else if (s.load[id] == ARRANCANDO && s.elapsed[id] >= START_S) {
            if (s.fault[id]) {
                fail_load(id);
                continue;
            }
            set_load(id, ON);
            if (is_doser(id)) {
                s.dose[id]++;
                send_doses();
                event("eventos", "Dosis aplicada", id);
            }
        } else if (s.load[id] == ON && is_doser(id) && s.elapsed[id] >= DOSE_S) {
            stop_load(id);
        }
        if (is_doser(id) && is_active(id) &&
            (s.load[CIRC] != ON || !s.nivel || s.cal.fase != CAL_INACTIVA)) {
            stop_load(id);
            event("eventos", "Dosificación detenida por protección", id);
        }
    }
}

static void want(int id, int on)
{
    if (s.load[id] == FALLA || is_active(id) == on) return;
    if (on) {
        if (start_load(id)) return;
    } else {
        stop_load(id);
    }
    event("eventos", on ? "Encendido automático" : "Apagado automático", id);
}

static int in_schedule(void)
{
    char now[8];
    stamp(now, sizeof(now), "%H:%M");
    int after = strcmp(now, s.p.luz_on) >= 0, before = strcmp(now, s.p.luz_off) < 0;
    return strcmp(s.p.luz_on, s.p.luz_off) <= 0 ? (after && before) : (after || before);
}

// Sin hora la luz espera (07_architecture.md).
static int want_light(void)
{
    if (!now_local()) return 0;
    int dark = s.natural < s.p.luz_umbral;
    if (!strcmp(s.p.luz_modo, "sensor")) return dark && s.lit_s < s.p.horas_luz * 3600;
    if (!strcmp(s.p.luz_modo, "mixto")) return dark && in_schedule();
    return in_schedule();
}

// Cuenta las horas de luz del día, que empieza en inicio_dia.
static void count_light(double dt)
{
    int64_t now = now_local();
    if (!now) return;
    int start = atoi(s.p.inicio_dia) * 3600 + atoi(s.p.inicio_dia + 3) * 60;
    int day = (int)((now - start) / 86400);
    if (day != s.light_day) {
        s.light_day = day;
        s.lit_s = 0;
    }
    if (s.load[LUZ] == ON || s.natural >= s.p.luz_umbral) s.lit_s += dt;
}

static int ready(int id) { return s.load[id] == OFF && !block_reason(id); }

// Falla grave: el agua no puede circular (06_faults.md). Vale en cualquier modo.
static void check_safe(void)
{
    const char *cause = !s.nivel ? "nivel" : s.load[CIRC] == FALLA ? "circulacion" : NULL;
    if (cause && !s.safe) {
        const char *msg = s.nivel ? "La bomba de circulación dejó de funcionar"
                                  : "El tanque se quedó sin solución";
        s.safe = cause;
        event("alarmas", msg, s.nivel ? CIRC : -1);
        aviso(msg, 1);
        s.dirty = 1;
    }
    if (s.safe) {
        for (int id = CIRC; id <= PH_DOWN; id++) {
            if (id == CIRC || is_doser(id)) stop_load(id);
        }
    }
}

// Valores que el equipo no puede corregir: solo avisa (04_dosing.md).
static void warn_once(int condition, int *warned, const char *msg)
{
    if (condition && !*warned) event("eventos", msg, -1);
    *warned = condition;
}

static void automatic(void)
{
    if (!s.safe) want(CIRC, 1);
    want(AIRE, 1);
    want(LUZ, want_light());
    if (s.t_amb > s.p.fan_t_on || s.hum > s.p.fan_h_on) want(FAN, 1);
    else if (s.t_amb < s.p.fan_t_off && s.hum < s.p.fan_h_off) want(FAN, 0);

    warn_once(s.ec > s.p.ec_max, &s.warned_ec, "EC por encima del máximo");
    warn_once(s.ph < s.p.ph_min, &s.warned_ph, "pH por debajo del mínimo");

    if (s.safe || is_active(NUT_A) || is_active(NUT_B) || is_active(PH_DOWN)) return;
    if (s.t - s.last_dose < SETTLE_S) return;
    if (s.ec < s.p.ec_min) {
        // A y B van juntos: si uno no puede, no se dosifica ninguno.
        if (!ready(NUT_A) || !ready(NUT_B)) return;
        start_load(NUT_A);
        start_load(NUT_B);
    } else if (s.ph > s.p.ph_max && ready(PH_DOWN)) {
        start_load(PH_DOWN);
    } else {
        return;
    }
    s.last_dose = s.t;
}

// ---- sensores simulados --------------------------------------------------

static double toward(double v, double target, double rate, double dt)
{
    return v + (target - v) * fmin(1, rate * dt);
}

static double clamp(double v, double lo, double hi) { return fmax(lo, fmin(hi, v)); }

static void update_sensors(double dt)
{
    // Deriva acelerada para que en la demo se vea actuar al equipo.
    s.ph += 0.004 * dt + noise(0.02);
    s.ec += -0.002 * dt + noise(0.01);
    if (s.load[PH_DOWN] == ON) s.ph -= 0.08 * dt;
    if (s.load[NUT_A] == ON) s.ec += 0.02 * dt;
    if (s.load[NUT_B] == ON) s.ec += 0.02 * dt;
    s.ph = round2(clamp(s.ph, 4, 8));
    s.ec = round2(clamp(s.ec, 0.4, 3));
    s.t_amb = round2(toward(s.t_amb, s.load[FAN] == ON ? 23.5 : 28.5, 0.008, dt) + noise(0.1));
    s.t_agua = round2(toward(s.t_agua, s.t_amb - 3, 0.005, dt) + noise(0.05));
    s.hum = round2(toward(s.hum, 58, 0.05, dt) + noise(0.6));
    s.luz = round2(s.natural + (s.load[LUZ] == ON ? 14 + noise(0.4) : 0));
    s.flujo = round2(s.load[CIRC] == ON ? 4.2 + noise(0.2) : 0);
}

// ---- calibración ---------------------------------------------------------

static double pattern(int i)
{
    static const double PH[2] = {7.00, 4.01}, EC[2] = {1.413, 2.764};
    return s.cal.ph ? PH[i] : EC[i];
}

static double at_temp(double p) { return p * (1 + 0.019 * (s.cal.temp - 25)); }

static double cal_target(void)
{
    double p = pattern(s.cal.paso - 1);
    return s.cal.ph ? (7 - p) * IDEAL_SLOPE * 0.97 : at_temp(p) * 0.94 + 0.03;
}

static void cal_measure(int paso)
{
    s.cal.paso = paso;
    s.cal.in_step = 0;
    s.cal.raw = cal_target() * 0.8 + (s.cal.ph ? 25 : 0);
    s.cal.fase = CAL_MEDIR;
}

static void cal_compute(void)
{
    cal_t *c = &s.cal;
    if (c->ph) {
        double percent = (c->captured[1] - c->captured[0]) / (pattern(0) - pattern(1)) / IDEAL_SLOPE * 100;
        c->ok = percent >= 85 && percent <= 105;
        c->valor = round(percent * 10) / 10;
        return;
    }
    double low = at_temp(pattern(0)), high = at_temp(pattern(1));
    double span = c->captured[1] - c->captured[0];
    if (span < 0.2) {
        c->ok = 0;
        c->valor = c->offset = 0;
        return;
    }
    double gain = (high - low) / span, offset = low - gain * c->captured[0];
    c->ok = gain >= 0.7 && gain <= 1.3 && fabs(offset) <= 0.2;
    c->valor = round3(gain);
    c->offset = round3(offset);
}

// Devuelve el motivo del rechazo, o NULL si se aceptó.
static const char *cal_command(const char *accion, const cJSON *cmd)
{
    cal_t *c = &s.cal;
    if (!strcmp(accion, "iniciar")) {
        const cJSON *sensor = cJSON_GetObjectItemCaseSensitive(cmd, "sensor");
        const cJSON *temp = cJSON_GetObjectItemCaseSensitive(cmd, "temp");
        if (c->fase != CAL_INACTIVA) return "Ya hay una calibración en curso";
        if (!cJSON_IsString(sensor)) return "Sensor o temperatura inválidos";
        int ph = !strcmp(sensor->valuestring, "ph");
        if (!ph && (strcmp(sensor->valuestring, "ec") || !cJSON_IsNumber(temp) ||
                    temp->valuedouble < 5 || temp->valuedouble > 40)) {
            return "Sensor o temperatura inválidos";
        }
        c->ph = ph;
        c->temp = ph ? 25 : temp->valuedouble;
        c->idle = 0;
        cal_measure(1);
        return NULL;
    }
    if (!strcmp(accion, "capturar") && c->fase == CAL_MEDIR) {
        if (c->in_step < STABLE_S) return "La lectura todavía no está estable";
        c->captured[c->paso - 1] = c->raw;
        c->idle = 0;
        if (c->paso < 2) {
            cal_measure(c->paso + 1);
        } else {
            cal_compute();
            c->fase = CAL_RESULTADO;
        }
        return NULL;
    }
    if (!strcmp(accion, "guardar") && c->fase == CAL_RESULTADO) {
        if (!c->ok) return "Resultado fuera de rango: no se guarda";
        stamp(c->ph ? c->last_ph : c->last_ec, sizeof(c->last_ph), "%d/%m %H:%M");
        c->saved = 1;
        c->fase = CAL_VOLVER;
        return NULL;
    }
    if (!strcmp(accion, "cancelar") && (c->fase == CAL_MEDIR || c->fase == CAL_RESULTADO)) {
        c->saved = 0;
        c->fase = CAL_VOLVER;
        return NULL;
    }
    // La dosificación sigue bloqueada hasta confirmar que la sonda volvió.
    if (!strcmp(accion, "terminar") && c->fase == CAL_VOLVER) {
        c->fase = CAL_INACTIVA;
        return NULL;
    }
    return "Orden de calibración fuera de secuencia";
}

static void cal_step(double dt)
{
    cal_t *c = &s.cal;
    if (c->fase == CAL_MEDIR) {
        c->in_step += dt;
        c->raw += (cal_target() - c->raw) * fmin(1, 0.6 * dt);
    }
    if (c->fase == CAL_MEDIR || c->fase == CAL_RESULTADO) {
        c->idle += dt;
        if (c->idle >= CAL_TIMEOUT_S) {
            c->saved = 0;
            c->fase = CAL_VOLVER;
            send_cal();
        }
    }
}

// ---- comandos ------------------------------------------------------------

static int load_index(const cJSON *item)
{
    if (!cJSON_IsString(item)) return -1;
    for (int i = 0; i < NLOADS; i++) {
        if (!strcmp(item->valuestring, IDS[i])) return i;
    }
    return -1;
}

static int valid_time(const cJSON *v)
{
    if (!cJSON_IsString(v)) return 0;
    const char *t = v->valuestring;
    return strlen(t) == 5 && t[2] == ':' && t[0] >= '0' && t[0] <= '2' && t[1] >= '0' &&
           t[1] <= '9' && t[3] >= '0' && t[3] <= '5' && t[4] >= '0' && t[4] <= '9' &&
           (t[0] < '2' || t[1] <= '3');
}

static int copy_text(char *out, size_t size, const cJSON *v)
{
    if (!cJSON_IsString(v) || strlen(v->valuestring) >= size) return 0;
    strcpy(out, v->valuestring);
    return 1;
}

static int copy_time(char *out, const cJSON *v)
{
    if (!valid_time(v)) return 0;
    memcpy(out, v->valuestring, 6);
    return 1;
}

static int copy_number(profile_t *p, size_t i, const cJSON *v)
{
    if (!cJSON_IsNumber(v) || v->valuedouble < NUMBERS[i].lo || v->valuedouble > NUMBERS[i].hi) return 0;
    *(double *)((char *)p + NUMBERS[i].offset) = v->valuedouble;
    return 1;
}

static int consistent(const profile_t *p)
{
    return p->ph_min < p->ph_max && p->ec_min < p->ec_max && p->fan_t_off < p->fan_t_on &&
           p->fan_h_off < p->fan_h_on && p->agua_min < p->agua_max;
}

// Perfil completo (whole = 1) o solo los ajustes sueltos del dashboard.
static void set_profile(const cJSON *j, int whole)
{
    profile_t p = s.p;
    int ok = 1;
#define GET(key) cJSON_GetObjectItemCaseSensitive(j, key)
    if (whole) {
        ok = copy_text(p.nombre, sizeof(p.nombre), GET("nombre")) &&
             copy_time(p.inicio_dia, GET("inicio_dia")) &&
             copy_text(p.luz_modo, sizeof(p.luz_modo), GET("luz_modo")) &&
             (!strcmp(p.luz_modo, "sensor") || !strcmp(p.luz_modo, "calendario") ||
              !strcmp(p.luz_modo, "mixto"));
    }
    ok = ok && copy_time(p.luz_on, GET("luz_on")) && copy_time(p.luz_off, GET("luz_off"));
    for (size_t i = 0; ok && i < NNUMBERS; i++) {
        const char *key = NUMBERS[i].key;
        if (whole || !strcmp(key, "ph_max") || !strcmp(key, "ec_min")) ok = copy_number(&p, i, GET(key));
    }
#undef GET
    if (s.encoder) {
        event("eventos", "Rechazado: se está usando el encoder", -1);
    } else if (ok && consistent(&p)) {
        s.p = p;
        event("eventos", whole ? "Perfil actualizado" : "Ajustes actualizados", -1);
    } else {
        event("eventos", "Rechazado: valores fuera de rango", -1);
    }
    send_profile();
}

// Controles de prueba: no existen en el equipo real.
static void sim_controls(const cJSON *c)
{
    int id = load_index(cJSON_GetObjectItemCaseSensitive(c, "falla"));
    if (id >= 0) {
        s.fault[id] = 1;
        if (s.load[id] == OFF) set_load(id, ARRANCANDO);
    }
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(c, "limpiar"))) memset(s.fault, 0, sizeof(s.fault));
    const cJSON *nivel = cJSON_GetObjectItemCaseSensitive(c, "nivel");
    if (cJSON_IsNumber(nivel)) {
        int ok = nivel->valueint != 0;
        s.nivel = ok;
    }
    const cJSON *encoder = cJSON_GetObjectItemCaseSensitive(c, "encoder");
    if (cJSON_IsBool(encoder)) {
        s.encoder = cJSON_IsTrue(encoder);
        send_device();
    }
    const cJSON *natural = cJSON_GetObjectItemCaseSensitive(c, "luz_natural");
    if (cJSON_IsNumber(natural)) s.natural = natural->valuedouble;
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(c, "ph_alto"))) {
        s.ph = 7.0;
        s.last_dose = s.t - SETTLE_S;
    }
}

// ---- registros de la SD (inventados) ---------------------------------------

#define LOG_DAYS 30      // días que "hay" en la SD simulada
#define LOG_BLOCK 850    // bytes de líneas por mensaje, para no pasar HAS_LINE_MAX

// Días desde 1970-01-01 (calendario gregoriano).
static int64_t day_number(int y, int m, int d)
{
    y -= m <= 2;
    int era = y / 400, yoe = y - era * 400;
    int doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
    return (int64_t)era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

// Línea n del día, sin la fecha. Siempre la misma para el mismo día.
static void data_line(char *out, size_t size, int64_t day, int n)
{
    double h = n / 60.0, w = (day % 7) * 0.9 + h * 0.26;
    int lit = h >= 6 && h < 22;
    snprintf(out, size, "%02d:%02d;%.2f;%.2f;%.1f;%.1f;%.0f;%.1f;%.1f;1;auto", n / 60, n % 60,
             6.1 + 0.25 * sin(w), 1.2 + 0.12 * sin(w * 0.7), 21 + 1.5 * sin((h - 9) * 0.26),
             24.5 + 3 * sin((h - 9) * 0.26), 58 + 8 * sin(w * 0.5), lit ? 14.2 : 0.2, 4.2 + 0.1 * sin(n * 0.4));
}

static const struct { int minute; const char *line; } LOG_EVENTS[] = {
    {360, "06:00;evento;luz;Encendido automático"},
    {555, "09:15;evento;nut_a;Dosis aplicada"},
    {555, "09:15;evento;nut_b;Dosis aplicada"},
    {870, "14:30;evento;fan;Encendido automático"},
    {1005, "16:45;evento;fan;Apagado automático"},
    {1320, "22:00;evento;luz;Apagado automático"},
};

// {"tipo":"rango"}: el día más viejo y el más nuevo que hay ("" si no hay).
static void send_range(void)
{
    char from[11] = "", to[11] = "";
    int64_t now = now_local();
    if (now) {
        time_t first = (time_t)((now / 86400 - (LOG_DAYS - 1)) * 86400), last = (time_t)now;
        strftime(from, sizeof(from), "%Y-%m-%d", gmtime(&first));
        strftime(to, sizeof(to), "%Y-%m-%d", gmtime(&last));
    }
    cJSON *out = cJSON_CreateObject();
    cJSON_AddStringToObject(out, "tipo", "rango");
    cJSON_AddStringToObject(out, "primero", from);
    cJSON_AddStringToObject(out, "ultimo", to);
    send("registro", out);
}

// {"dia":"AAAA-MM-DD","tipo":"datos"|"eventos","desde":N}
static void send_record(const cJSON *req)
{
    const cJSON *dia = cJSON_GetObjectItemCaseSensitive(req, "dia");
    const cJSON *tipo = cJSON_GetObjectItemCaseSensitive(req, "tipo");
    const cJSON *desde = cJSON_GetObjectItemCaseSensitive(req, "desde");
    int y, m, d;
    if (cJSON_IsString(tipo) && !strcmp(tipo->valuestring, "rango")) {
        send_range();
        return;
    }
    if (!cJSON_IsString(dia) || strlen(dia->valuestring) != 10 || !cJSON_IsString(tipo) ||
        !cJSON_IsNumber(desde) || desde->valueint < 0 ||
        sscanf(dia->valuestring, "%4d-%2d-%2d", &y, &m, &d) != 3) {
        return;
    }
    int events = !strcmp(tipo->valuestring, "eventos");
    if (!events && strcmp(tipo->valuestring, "datos")) return;

    int64_t now = now_local(), day = day_number(y, m, d);
    int64_t age = now / 86400 - day;
    // Minutos registrados de ese día: hoy, hasta ahora; sin hora o fuera de la SD, ninguno.
    int minutes = !now || age < 0 || age >= LOG_DAYS ? 0 : age ? 1440 : (int)(now % 86400 / 60) + 1;
    int count = minutes;
    if (events) {
        count = 0;
        while (count < (int)(sizeof(LOG_EVENTS) / sizeof(LOG_EVENTS[0])) && LOG_EVENTS[count].minute < minutes) count++;
    }

    cJSON *out = cJSON_CreateObject();
    cJSON_AddStringToObject(out, "dia", dia->valuestring);
    cJSON_AddStringToObject(out, "tipo", tipo->valuestring);
    cJSON_AddNumberToObject(out, "desde", desde->valueint);
    cJSON *lines = cJSON_AddArrayToObject(out, "lineas");
    int n = desde->valueint;
    size_t used = 0;
    for (; n < count; n++) {
        char text[96];
        if (events) snprintf(text, sizeof(text), "%s", LOG_EVENTS[n].line);
        else data_line(text, sizeof(text), day, n);
        used += strlen(text) + 3;
        if (used > LOG_BLOCK) break;
        cJSON_AddItemToArray(lines, cJSON_CreateString(text));
    }
    cJSON_AddBoolToObject(out, "fin", n >= count);
    send("registro", out);
}

static void command(const cJSON *cmd)
{
    // Antes de actualizar el firmware: apaga las cargas y espera el reinicio.
    if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(cmd, "actualizar"))) {
        const char *reason = s.safe ? "El equipo está en modo Seguro"
                             : s.cal.fase != CAL_INACTIVA ? "Hay una calibración en curso" : NULL;
        cJSON *d = cJSON_CreateObject();
        cJSON_AddBoolToObject(d, "lista", !reason);
        if (reason) {
            cJSON_AddStringToObject(d, "motivo", reason);
        } else {
            for (int id = 0; id < NLOADS; id++) stop_load(id);
            send_loads();
            s.updating = UPDATE_WAIT_S;
        }
        send("actualizacion", d);
        return;
    }
    const cJSON *log_request = cJSON_GetObjectItemCaseSensitive(cmd, "registro");
    if (cJSON_IsObject(log_request)) {
        send_record(log_request);  // solo lee: no cambia el estado del equipo
        return;
    }
    const cJSON *cal = cJSON_GetObjectItemCaseSensitive(cmd, "cal");
    const cJSON *modo = cJSON_GetObjectItemCaseSensitive(cmd, "modo");
    const cJSON *ajustes = cJSON_GetObjectItemCaseSensitive(cmd, "ajustes");
    const cJSON *test = cJSON_GetObjectItemCaseSensitive(cmd, "sim");
    const cJSON *perfil = cJSON_GetObjectItemCaseSensitive(cmd, "perfil");
    s.idle = 0;
    int carga = load_index(cJSON_GetObjectItemCaseSensitive(cmd, "carga"));
    int reset = load_index(cJSON_GetObjectItemCaseSensitive(cmd, "reset"));

    if (cJSON_IsString(cal)) {
        const char *rejected = cal_command(cal->valuestring, cmd);
        char msg[96];
        snprintf(msg, sizeof(msg), "%s%s", rejected ? "Rechazado: " : "Calibración: ",
                 rejected ? rejected : cal->valuestring);
        event("eventos", msg, -1);
        supervise(0);  // corta una dosis en curso sin esperar
        send_cal();
        send_loads();
    } else if (cJSON_IsString(modo) && (!strcmp(modo->valuestring, "auto") || !strcmp(modo->valuestring, "manual"))) {
        if (s.safe) {
            event("eventos", "Rechazado: el equipo está en modo Seguro", -1);
        } else if (s.cal.fase != CAL_INACTIVA) {
            event("eventos", "Rechazado: hay una calibración en curso", -1);
        } else {
            s.manual = !strcmp(modo->valuestring, "manual");
            event("eventos", s.manual ? "Modo manual" : "Modo automático", -1);
        }
        send_loads();
    } else if (carga >= 0) {
        if (!s.manual) {
            event("eventos", "Rechazado: el equipo está en automático", carga);
        } else {
            const char *reason = NULL;
            if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(cmd, "on"))) reason = start_load(carga);
            else stop_load(carga);
            if (reason) {
                char msg[96];
                snprintf(msg, sizeof(msg), "Rechazado: %s", reason);
                event("eventos", msg, carga);
            }
        }
        send_loads();
    } else if (reset >= 0) {
        if (s.load[reset] == FALLA) {
            set_load(reset, OFF);
            event("eventos", "Falla rearmada", reset);
        }
        send_loads();
    } else if (cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(cmd, "rearme"))) {
        if (!s.safe) {
            event("eventos", "Rechazado: no está en modo Seguro", -1);
        } else if (!s.nivel || s.fault[CIRC]) {
            event("eventos", "Rechazado: la causa sigue presente", -1);
        } else {
            set_load(CIRC, OFF);
            s.safe = NULL;
            s.manual = 0;
            event("eventos", "Modo Seguro rearmado", -1);
        }
        send_loads();
    } else if (cJSON_IsObject(perfil)) {
        set_profile(perfil, 1);
    } else if (cJSON_IsObject(ajustes)) {
        set_profile(ajustes, 0);
    } else if (cJSON_IsObject(test)) {
        sim_controls(test);
    }
}

// ---- interfaz ------------------------------------------------------------

void has_sim_init(has_sim_tx_t tx, void *ctx)
{
    memset(&s, 0, sizeof(s));
    s.tx = tx;
    s.ctx = ctx;
    s.p = LECHUGA;
    s.natural = 0.2;
    s.ph = 6.1;
    s.ec = 1.2;
    s.t_agua = 21.4;
    s.t_amb = 24.8;
    s.hum = 58;
    s.luz = 0.2;
    s.nivel = 1;
    s.last_dose = -SETTLE_S;
    s.day = -1;
    strcpy(s.version, "1.0");
}

void has_sim_set_version(const char *version)
{
    snprintf(s.version, sizeof(s.version), "%s", version);
}

void has_sim_rx(char *line)
{
    if (!has_frame_check(line)) return;
    cJSON *msg = cJSON_Parse(line);
    const cJSON *t = cJSON_GetObjectItemCaseSensitive(msg, "t");
    const cJSON *d = cJSON_GetObjectItemCaseSensitive(msg, "d");
    if (cJSON_IsString(t) && cJSON_IsObject(d)) {
        if (!strcmp(t->valuestring, "cmd")) {
            command(d);
            if (s.dirty) send_loads();
        } else if (!strcmp(t->valuestring, "pedir")) {
            announce();
        } else if (!strcmp(t->valuestring, "hora")) {
            const cJSON *epoch = cJSON_GetObjectItemCaseSensitive(d, "epoch");
            const cJSON *tz = cJSON_GetObjectItemCaseSensitive(d, "tz_min");
            if (cJSON_IsNumber(epoch) && cJSON_IsNumber(tz)) {
                int had_time = s.epoch_local != 0;
                s.epoch_local = (int64_t)epoch->valuedouble + tz->valueint * 60;
                s.epoch_at = s.t;
                if (!had_time) {
                    send_doses();  // vuelve el límite completo
                    send_device();
                }
            }
        }
    }
    cJSON_Delete(msg);
}

void has_sim_step(double dt)
{
    s.t += dt;
    // El cupo de dosis se renueva al cambiar el día; sin hora, cada 24 h de uso.
    int64_t now = now_local();
    int renew = 0;
    if (now) {
        int day = (int)(now / 86400);
        renew = s.day >= 0 && day != s.day;
        s.day = day;
    } else if (s.t - s.quota_from >= 86400) {
        renew = 1;
    }
    if (renew) {
        memset(s.dose, 0, sizeof(s.dose));
        s.quota_from = s.t;
        send_doses();
        event("eventos", "Contador de dosis reiniciado", -1);
    }
    update_sensors(dt);
    int measuring = s.cal.fase == CAL_MEDIR;
    cal_step(dt);
    // Desde Manual vuelve solo tras un rato sin actividad (05_operating_modes.md).
    if (s.manual && (s.idle += dt) >= MANUAL_TIMEOUT_S) {
        s.manual = 0;
        event("eventos", "Vuelve a automático por inactividad", -1);
        aviso("El equipo volvió de Manual a Automático", 0);
        s.dirty = 1;
    }
    check_safe();
    // Si el reinicio para actualizar no llega, sigue funcionando.
    if (s.updating > 0) s.updating -= dt;
    else if (!s.manual) automatic();
    supervise(dt);
    check_safe();
    count_light(dt);
    if (s.dirty) send_loads();
    if (measuring) send_cal();
    send_sensors();
    send_readings();
}
