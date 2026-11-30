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
    P("REC_V",     rec_max_cms,      TAUGHT_REC_MAX_CMS,       3.0f,  80.0f),
    P("CORRIDOR",  corridor_cm,      TAUGHT_CORRIDOR_CM,       0.0f,  20.0f),
    P("DIAG_HALT", diag_halt_mm,     TAUGHT_DIAG_HALT_MM,      10.0f, 100.0f),
    P("FENCE",     fence_cm,         TAUGHT_FENCE_CM,          5.0f,  60.0f),
    P("FENCE_RUN", fence_run_cm,     TAUGHT_FENCE_RUN_CM,      5.0f,  100.0f),
    P("DET_SIDE",  detour_side_cm,   TAUGHT_DETOUR_SIDE_CM,    6.0f,  30.0f),
    P("DET_MAX",   detour_max,       TAUGHT_DETOUR_MAX,        0.0f,  5.0f),
    P("EARLY_MIN", early_min_mm,     TAUGHT_EARLY_MIN_MM,      110.0f, 500.0f),
    P("EARLY_MAX", early_max_mm,     TAUGHT_EARLY_MAX_MM,      110.0f, 500.0f),
    P("FIX_GAIN",  fix_gain,         TAUGHT_FIX_GAIN,          0.0f,  0.2f),
    P("FIX_MAX",   fix_max_cm,       TAUGHT_FIX_MAX_CM,        0.0f,  15.0f),
    P("GYRO_K",    gyro_scale,       IMU_GYRO_SCALE,           0.9f,  1.1f),
    P("YAW_K",     yaw_k,            YAW_RATE_DAMP_GAIN,       0.0f,  2.0f),
    P("LINE_EN",   line_en,          LINE_GUARD_DEFAULT_EN,  0.0f, 1.0f),
    P("LINE_THR",  line_thr,         LINE_DEFAULT_THRESHOLD, 100.0f, 4000.0f),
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

void params_export(float *out)
{
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        out[i] = params_value(i);
    }
}

uint32_t params_crc(const float *in, uint32_t count)
{
    uint32_t h = 2166136261U;            /* FNV-1a */
    const uint8_t *b = (const uint8_t *)in;

    for (uint32_t i = 0U; i < count * (uint32_t)sizeof(float); i++) {
        h = (h ^ b[i]) * 16777619U;
    }
    return h;
}

bool params_import(const float *in, uint32_t count, uint32_t crc)
{
    /* A count that differs is a firmware with another table: order means nothing then. */
    if (count != N_PARAMS || params_crc(in, count) != crc) {
        return false;
    }
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        if (!(in[i] >= k_defs[i].lo && in[i] <= k_defs[i].hi)) {
            return false;
        }
    }
    for (uint8_t i = 0; i < N_PARAMS; i++) {
        (void)params_set(k_defs[i].name, in[i]);
    }
    return true;
}

uint8_t params_count(void) { return N_PARAMS; }
const char *params_name(uint8_t index) { return index < N_PARAMS ? k_defs[index].name : ""; }
float params_value(uint8_t index)
{
    (void)params();
    return index < N_PARAMS ? *(float *)((char *)&s_buf[s_active] + k_defs[index].offset) : 0.0f;
}
