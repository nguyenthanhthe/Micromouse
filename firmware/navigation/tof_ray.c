#include "tof_ray.h"

#include <math.h>

#include "golden_path.h"
#include "robot_config.h"

#define CUBE_HALF_CM     5.0f
#define CUBE_DIAG_CM     7.1f
#define CONE_SLACK_RAD   0.35f    /* TUNE: heading drift + soft cone edge */

static const float k_mount_x[TOF_COUNT] = TOF_MOUNT_X_CM;
static const float k_mount_y[TOF_COUNT] = TOF_MOUNT_Y_CM;
static const float k_mount_a[TOF_COUNT] = TOF_MOUNT_ANGLE_RAD;

bool tof_ray_hits_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    float c = cosf(pose->th), s = sinf(pose->th);
    float px = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor];
    float py = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor];
    float a = pose->th + k_mount_a[sensor];
    float dx = cosf(a), dy = sinf(a);
    float r = 0.1f * (float)range_mm;

    for (uint8_t i = 0; i < g_static_cube_count; i++) {
        float vx = 0.1f * (float)g_static_cubes[i].x_mm - px, vy = 0.1f * (float)g_static_cubes[i].y_mm - py;
        float along = vx * dx + vy * dy, lateral = vx * dy - vy * dx;

        if (along <= 0.0f) {
            continue;                        /* behind the sensor */
        }
        /* Closest point of the cube, and how wide it looks from here. */
        float ex = fabsf(vx) - CUBE_HALF_CM, ey = fabsf(vy) - CUBE_HALF_CM;
        float nearest = sqrtf((ex > 0.0f ? ex * ex : 0.0f) + (ey > 0.0f ? ey * ey : 0.0f));
        float half_width = atan2f(CUBE_DIAG_CM, sqrtf(vx * vx + vy * vy));

        /* ponytail: 3 cm near-slack absorbs +-2 cm cube jitter without masking an adjacent 10 cm candidate cube */
        if (fabsf(atan2f(lateral, along)) <= TOF_HALF_FOV_RAD + half_width + CONE_SLACK_RAD &&
            r >= nearest - 3.0f && r <= nearest + CUBE_DIAG_CM + TOF_STATIC_TOL_CM) {
            return true;
        }
    }
    return false;
}

void tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm)
{
    float c = cosf(pose->th), s = sinf(pose->th);
    float a = pose->th + k_mount_a[sensor];
    float r = 0.1f * (float)range_mm;

    *x_cm = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor] + r * cosf(a);
    *y_cm = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor] + r * sinf(a);
}

void tof_ray_cube_center(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *cx_cm, float *cy_cm)
{
    float c = cosf(pose->th), s = sinf(pose->th);
    float a = pose->th + k_mount_a[sensor];
    float r = 0.1f * (float)range_mm + CUBE_HALF_CM;

    *cx_cm = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor] + r * cosf(a);
    *cy_cm = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor] + r * sinf(a);
}

/* ---- wall re-localization ------------------------------------------------ */
#define TOF_SIN_DIAG 0.64278761f     /* sin 40 deg: the diagonals point +-40 deg, TOF_MOUNT_ANGLE_RAD */

bool tof_wall_realign_step(const tof_ray_t *ray, pose_t *pose_inout, float dt)
{
    if (ray == NULL || pose_inout == NULL || !(dt > 0.0f) || dt > 0.1f) {
        return false;
    }
    if (!(ray->omega_rads == ray->omega_rads) || fabsf(ray->omega_rads) > TOF_REALIGN_OMEGA_MAX) {
        return false;                    /* turning: the beams sweep, geometry invalid */
    }
    if (ray->d_left_mm == VL53L0X_OUT_OF_RANGE || ray->d_right_mm == VL53L0X_OUT_OF_RANGE) {
        return false;                    /* one side open: no corridor */
    }

    /* Slant beam distance -> perpendicular wall clearance. */
    float p_l = (float)ray->d_left_mm * TOF_SIN_DIAG;
    float p_r = (float)ray->d_right_mm * TOF_SIN_DIAG;
    if (p_l < (float)TOF_WALL_MIN_MM || p_l > (float)TOF_WALL_MAX_MM ||
        p_r < (float)TOF_WALL_MIN_MM || p_r > (float)TOF_WALL_MAX_MM) {
        return false;                    /* outside the corridor window */
    }

    /* Lateral offset from the corridor centre, + = car left of centre.
     * With both beams at 45 deg to walls parallel to the travel direction,
     * (d_right - d_left)/2 is the slant half-difference; the mounts are not
     * symmetric (left +38.6 mm, right -30.0 mm off the axle), so a centred
     * car does not read zero and the span is compensated here. */
    float e_y = 0.05f * ((float)ray->d_right_mm - (float)ray->d_left_mm);   /* cm */
    float offset = TOF_SIN_DIAG * e_y - 0.5f * (k_mount_y[TOF_DIAG_LEFT] + k_mount_y[TOF_DIAG_RIGHT]);

    float d_lat = TOF_REALIGN_GAIN * offset * dt;
    if (d_lat > TOF_REALIGN_MAX_STEP_CM) {
        d_lat = TOF_REALIGN_MAX_STEP_CM;
    } else if (d_lat < -TOF_REALIGN_MAX_STEP_CM) {
        d_lat = -TOF_REALIGN_MAX_STEP_CM;
    }

    /* Nudge along the car's left axis, never the world axes. */
    float c = cosf(pose_inout->th), s = sinf(pose_inout->th);
    pose_inout->x -= d_lat * s;
    pose_inout->y += d_lat * c;
    return true;
}
