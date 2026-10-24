#include "params.h"

#include <stddef.h>

#include "robot_config.h"

typedef struct {
    const char *name;
    size_t offset;
    float def, lo, hi;
} param_def_t;

#define P(name, field, def, lo, hi) { name, offsetof(params_t, field), def, lo, hi }

/* Ranges reject typos, not bad tuning: they bound what the hardware can take. */
static const param_def_t k_defs[] = {
    P("KV",        pid_kv,           PID_KV_V_PER_CMS,         0.0f,  0.5f),
    P("KS",        pid_ks,           PID_KS_V,                 0.0f,  3.0f),
    P("KP",        pid_kp,           PID_KP_V_PER_CMS,         0.0f,  1.0f),
    P("KI",        pid_ki,           PID_KI_V_PER_CM,          0.0f,  10.0f),
    P("KD",        pid_kd,           PID_KD_V_S2_PER_CM,       0.0f,  1.275f),
    P("SLEW",      slew_duty,        MOTOR_SLEW_RATE_DUTY_MAX, 0.01f, 2.0f),
    P("CRUISE",    cruise_cms,       CRUISE_SPEED_CMS,         0.0f,  80.0f),
    P("ACCEL",     accel_cms2,       ACCEL_CMS2,               1.0f,  500.0f),
    P("DECEL",     decel_cms2,       DECEL_CMS2,               1.0f,  500.0f),
    P("LA_MIN",    la_min_cm,        LOOKAHEAD_MIN_CM,         2.0f,  30.0f),
    P("LA_MAX",    la_max_cm,        LOOKAHEAD_MAX_CM,         2.0f,  30.0f),
    P("LA_KV",     la_kv_s,          LOOKAHEAD_KV_S,           0.0f,  2.0f),
    P("OMEGA_MAX", omega_max_rads,   OMEGA_MAX_RADS,           0.1f,  10.0f),
    P("ALAT",      a_lat_cms2,       A_LAT_MAX_CMS2,           50.0f, 1000.0f),
    P("XTEK",      xte_k,            PP_XTE_GAIN,              0.0f,  1.5f),
    P("MAN_V",     manual_speed_cms, MANUAL_SPEED_CMS,         0.0f,  80.0f),
    P("MAN_W",     manual_turn_rads, MANUAL_TURN_RADS,         0.0f,  10.0f),
};

#define N_PARAMS ((uint8_t)(sizeof k_defs / sizeof k_defs[0]))

static params_t s_buf[2];
static volatile uint8_t s_active;   /* 0 or 1: which buffer is published */
static bool s_loaded;

static bool streq_ci(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char ca = (*a >= 'a' && *a <= 'z') ? (char)(*a - 'a' + 'A') : *a;
        char cb = (*b >= 'a' && *b <= 'z') ? (char)(*b - 'a' + 'A') : *b;
        if (ca != cb) {
            return false;
        }
    }
    return *a == *b;
}

static int find(const char *name)
{
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        if (streq_ci(name, k_defs[i].name)) {
            return i;
        }
    }
    return -1;
}

const params_t *params(void)
{
    if (!s_loaded) {
        params_reset();
    }
    return &s_buf[s_active];
}

/* Copy the live set into the shadow buffer, change one field there, then
 * publish with a single byte store. The ISR only ever reads the published
 * buffer, so it never sees a half-written value and never blocks. */
void params_snapshot(params_t *out)
{
    if (!s_loaded) {
        params_reset();
    }
    uint8_t i = s_active;            /* atomic byte load */
    *out = s_buf[i];                 /* the writer only touches the other buffer */
}

void params_reset(void)
{
    uint8_t inact = (uint8_t)(s_active ^ 1U);
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        *((float *)((char *)&s_buf[inact] + k_defs[i].offset)) = k_defs[i].def;
    }
    s_active = inact;
    /* Also populate the other buffer so both match initially */
    uint8_t other = (uint8_t)(inact ^ 1U);
    s_buf[other] = s_buf[inact];
    s_loaded = true;
}

bool params_set(const char *name, float value)
{
    int i = find(name);

    (void)params();
    /* NaN fails both comparisons, so it is rejected too. */
    if (i < 0 || !(value >= k_defs[i].lo && value <= k_defs[i].hi)) {
        return false;
    }
    uint8_t inact = (uint8_t)(s_active ^ 1U);
    s_buf[inact] = s_buf[s_active];
    *((float *)((char *)&s_buf[inact] + k_defs[i].offset)) = value;
    s_active = inact;                /* publish */
    return true;
}

bool params_get(const char *name, float *out)
{
    int i = find(name);
    if (i < 0) {
        return false;
    }
    (void)params();
    *out = *(float *)((char *)&s_buf[s_active] + k_defs[i].offset);
    return true;
}

bool params_range(const char *name, float *lo, float *hi)
{
    int i = find(name);

    if (i < 0) {
        return false;
    }
    *lo = k_defs[i].lo;
    *hi = k_defs[i].hi;
    return true;
}

uint8_t params_count(void) { return N_PARAMS; }
const char *params_name(uint8_t index) { return index < N_PARAMS ? k_defs[index].name : ""; }
float params_value(uint8_t index)
{
    (void)params();
    return index < N_PARAMS ? *(float *)((char *)&s_buf[s_active] + k_defs[index].offset) : 0.0f;
}
