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
    P("SLEW",      slew_duty,        MOTOR_SLEW_RATE_DUTY_MAX, 0.01f, 2.0f),
    P("CRUISE",    cruise_cms,       CRUISE_SPEED_CMS,         0.0f,  80.0f),
    P("ACCEL",     accel_cms2,       ACCEL_CMS2,               1.0f,  500.0f),
    P("DECEL",     decel_cms2,       DECEL_CMS2,               1.0f,  500.0f),
    P("LA_MIN",    la_min_cm,        LOOKAHEAD_MIN_CM,         2.0f,  30.0f),
    P("LA_MAX",    la_max_cm,        LOOKAHEAD_MAX_CM,         2.0f,  30.0f),
    P("LA_KV",     la_kv_s,          LOOKAHEAD_KV_S,           0.0f,  2.0f),
    P("OMEGA_MAX", omega_max_rads,   OMEGA_MAX_RADS,           0.1f,  10.0f),
    P("MAN_V",     manual_speed_cms, MANUAL_SPEED_CMS,         0.0f,  80.0f),
    P("MAN_W",     manual_turn_rads, MANUAL_TURN_RADS,         0.0f,  10.0f),
};

#define N_PARAMS ((uint8_t)(sizeof k_defs / sizeof k_defs[0]))

static params_t s_params;
static bool s_loaded;

static float *field(uint8_t i) { return (float *)((char *)&s_params + k_defs[i].offset); }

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

void params_reset(void)
{
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        *field(i) = k_defs[i].def;
    }
    s_loaded = true;
}

/* Lazy defaults: readers in the ISR may run before app_init() calls reset. */
const params_t *params(void)
{
    if (!s_loaded) {
        params_reset();
    }
    return &s_params;
}

bool params_set(const char *name, float value)
{
    int i = find(name);

    (void)params();
    /* NaN fails both comparisons, so it is rejected too. */
    if (i < 0 || !(value >= k_defs[i].lo && value <= k_defs[i].hi)) {
        return false;
    }
    *field((uint8_t)i) = value;
    return true;
}

bool params_get(const char *name, float *value)
{
    int i = find(name);

    if (i < 0) {
        return false;
    }
    (void)params();
    *value = *field((uint8_t)i);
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
    return index < N_PARAMS ? *field(index) : 0.0f;
}
