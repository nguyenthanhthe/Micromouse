/* Run-time tunable parameters.
 *
 * Defaults come from robot_config.h; the hub changes them over the link ($SET)
 * without reflashing, and $SAVE keeps them across a power loss.
 *
 * Writer: the main loop, through params_set(). Readers: any context,
 * including the 1 kHz ISR. Every field is one aligned 32-bit float, so each
 * read and write is a single atomic access on the Cortex-M4.
 */
#ifndef PARAMS_H
#define PARAMS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float pid_kv, pid_ks, pid_kp, pid_ki, pid_kd;   /* wheel speed loop */
    float slew_duty;                        /* max duty change per speed-loop step */
    float cruise_cms, accel_cms2, decel_cms2;
    float la_min_cm, la_max_cm, la_kv_s;    /* adaptive pure-pursuit lookahead */
    float omega_max_rads;
    float a_lat_cms2;                       /* lateral accel limit: v_corner = sqrt(a_lat * R) */
    float xte_k;                            /* cross-track pull-in gain, 0 = plain pure pursuit */
    float manual_speed_cms, manual_turn_rads;
    float rec_max_cms, corridor_cm, diag_halt_mm;   /* taught run, robot_config.h */
    float fence_cm, fence_run_cm;
    float detour_side_cm, detour_max, early_min_mm, early_max_mm;
    float fix_gain, fix_max_cm;
    float gyro_scale;                       /* yaw rate multiplier, measured by hand turns */
    float yaw_k;                            /* gyro yaw-rate feedback damping in 200 Hz loop */
    float line_en, line_thr;                /* ITR1502 line guard enable & ADC threshold */
} params_t;

const params_t *params(void);
void params_snapshot(params_t *out);   /* consistent copy, safe to call from the ISR */
void params_reset(void);                            /* back to robot_config.h */
bool params_set(const char *name, float value);     /* false: unknown name or out of range */
bool params_get(const char *name, float *value);    /* false: unknown name */
bool params_range(const char *name, float *lo, float *hi);

uint8_t     params_count(void);
const char *params_name(uint8_t index);
float       params_value(uint8_t index);

/* Flash image: params_count() floats in table order. */
void     params_export(float *out);
bool     params_import(const float *in, uint32_t count, uint32_t crc);   /* false: left at the defaults */
uint32_t params_crc(const float *in, uint32_t count);

#endif
