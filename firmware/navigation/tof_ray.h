/* Geometry of one ToF sample: where the beam of a sensor ended. */
#ifndef TOF_RAY_H
#define TOF_RAY_H

#include <stdbool.h>
#include <stdint.h>

#include "odometry.h"
#include "vl53l0x.h"

/* The two diagonal sensors: the only ones whose beams cross the side walls
 * while the car drives straight (the +-10 deg fronts look along the wall). */
#define TOF_DIAG_LEFT  0U    /* XSHUT_1, mounted +45 deg */
#define TOF_DIAG_RIGHT 3U    /* XSHUT_4, mounted -45 deg */

/* Inputs of one wall re-localization step. */
typedef struct {
    uint16_t d_left_mm;      /* diagonal left beam, VL53L0X_OUT_OF_RANGE when open */
    uint16_t d_right_mm;     /* diagonal right beam */
    float omega_rads;        /* current yaw rate of the car */
} tof_ray_t;

/* True when one of the static cubes of the map accounts for this return. */
bool tof_ray_hits_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm);

/* Position (cm, same frame as the pose) of the surface a ToF sample hit - used for Run-1 mapping. */
void tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm);

/* Estimated centre (cm, same frame as pose) of a 10x10 cm cube behind a ToF surface hit (+5 cm along beam). */
void tof_ray_cube_center(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *cx_cm, float *cy_cm);

/* 9-ray VL53L0X cone (+-12.5 deg) expected distance to the nearest static cube (cm).
 * Returns > max_cm when no static cube intersects the cone within max_cm. */
float tof_expected_static_cm(const pose_t *pose, uint8_t sensor, float max_cm);

/* Static-map ToF localization (odometry anti-drift): compares one ToF sample against
 * the 9-ray cone expectation on the 17 static cubes and computes a bounded least-squares
 * pose nudge (d_lat_cm, d_fwd_cm, optional d_th_rad). Returns true if valid & observable. */
bool tof_localize_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm,
                         float max_err_cm, float max_step_cm,
                         float *d_lat_cm, float *d_fwd_cm, float *d_th_rad);

/* Wall re-localization: when both diagonal beams see the side walls inside
 * the perpendicular clearance window (TOF_WALL_MIN_MM..MAX_MM) and the car
 * is not turning (|omega| <= TOF_REALIGN_OMEGA_MAX), nudge pose_inout
 * toward the corridor centre along the car's left axis by
 * TOF_REALIGN_GAIN * offset * dt. Returns true when a nudge was applied.
 * Call every tracker step with the freshest diagonal ranges; feed ranges a
 * static cube explains as VL53L0X_OUT_OF_RANGE (a cube is not a wall). */
bool tof_wall_realign_step(const tof_ray_t *ray, pose_t *pose_inout, float dt);

#endif
