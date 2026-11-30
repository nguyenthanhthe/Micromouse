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

/* Ray-AABB slab intersection: distance >= 0 along unit ray (dx,dy) from (px,py) to
 * 10x10 cm cube centred at (cx,cy); returns -1.0f on miss. */
static float ray_hit_cube_cm(float px, float py, float dx, float dy, float cx, float cy)
{
    float tmin = 0.0f, tmax = 1e9f;
    const float p[2] = { px, py }, d[2] = { dx, dy };
    const float lo[2] = { cx - CUBE_HALF_CM, cy - CUBE_HALF_CM };
    const float hi[2] = { cx + CUBE_HALF_CM, cy + CUBE_HALF_CM };

    for (int k = 0; k < 2; k++) {
        if (fabsf(d[k]) < 1e-6f) {
            if (p[k] < lo[k] || p[k] > hi[k]) {
                return -1.0f;
            }
        } else {
            float t1 = (lo[k] - p[k]) / d[k], t2 = (hi[k] - p[k]) / d[k];
            if (t1 > t2) {
                float tmp = t1;
                t1 = t2;
                t2 = tmp;
            }
            if (t1 > tmin) {
                tmin = t1;
            }
            if (t2 < tmax) {
                tmax = t2;
            }
            if (tmin > tmax) {
                return -1.0f;
            }
        }
    }
    return tmin;
}

float tof_expected_static_cm(const pose_t *pose, uint8_t sensor, float max_cm)
{
    if (pose == NULL || sensor >= TOF_COUNT || !(max_cm > 0.0f)) {
        return max_cm + 1.0f;
    }
    float c = cosf(pose->th), s = sinf(pose->th);
    float px = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor];
    float py = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor];
    float best = max_cm + 1.0f;
    float reach2 = (max_cm + CUBE_DIAG_CM) * (max_cm + CUBE_DIAG_CM);

    for (int f = -4; f <= 4; f++) {                  /* 9 rays spanning +-12.5 deg VL53L0X cone */
        float a = pose->th + k_mount_a[sensor] + (float)f * (TOF_HALF_FOV_RAD * 0.25f);
        float dx = cosf(a), dy = sinf(a);
        for (uint8_t i = 0; i < g_static_cube_count; i++) {
            float cx = 0.1f * (float)g_static_cubes[i].x_mm;
            float cy = 0.1f * (float)g_static_cubes[i].y_mm;
            float vx = cx - px, vy = cy - py;
            if (vx * vx + vy * vy > reach2) {
                continue;
            }
            float r = ray_hit_cube_cm(px, py, dx, dy, cx, cy);
            if (r >= 0.0f && r < best) {
                best = r;
            }
        }
    }
    return best;
}

bool tof_localize_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm,
                         float max_err_cm, float max_step_cm,
                         float *d_lat_cm, float *d_fwd_cm, float *d_th_rad)
{
    const float h = 0.5f;
    const float lever_cm = 20.0f;                    /* yaw lever arm: 1 cm shift <-> 0.05 rad */
    const float gain = 0.10f;

    if (d_lat_cm != NULL) { *d_lat_cm = 0.0f; }
    if (d_fwd_cm != NULL) { *d_fwd_cm = 0.0f; }
    if (d_th_rad != NULL) { *d_th_rad = 0.0f; }
    if (pose == NULL || sensor >= TOF_COUNT || range_mm < 25U || range_mm > 500U ||
        !(max_err_cm > 0.0f) || !(max_step_cm > 0.0f)) {
        return false;
    }
    float r = 0.1f * (float)range_mm;
    float max_cm = r + 2.0f * max_err_cm;
    float r0 = tof_expected_static_cm(pose, sensor, max_cm);
    float err = r - r0;
    if (r0 > max_cm || fabsf(err) > max_err_cm) {
        return false;                                /* unexplained hit or outside static gate */
    }
    float c = cosf(pose->th), s = sinf(pose->th);
    pose_t p = *pose;
    p.x -= h * s;
    p.y += h * c;
    float g_lat = (tof_expected_static_cm(&p, sensor, max_cm + 1.0f) - r0) / h;

    p = *pose;
    p.x += h * c;
    p.y += h * s;
    float g_fwd = (tof_expected_static_cm(&p, sensor, max_cm + 1.0f) - r0) / h;

    float g_ang = 0.0f;
    if (d_th_rad != NULL) {
        p = *pose;
        p.th += h / lever_cm;
        g_ang = (tof_expected_static_cm(&p, sensor, max_cm + 1.0f) - r0) / h;
    }

    float g2 = g_lat * g_lat + g_fwd * g_fwd + g_ang * g_ang;
    if (g2 < 0.04f || !(g2 == g2)) {
        return false;                                /* ray grazing parallel to face: unobservable */
    }
    float alpha = gain * err / g2;
    float dl = alpha * g_lat;
    float df = alpha * g_fwd;
    float trans = hypotf(dl, df);
    if (trans > max_step_cm) {
        float sc = max_step_cm / trans;
        dl *= sc;
        df *= sc;
    }
    if (d_lat_cm != NULL) { *d_lat_cm = dl; }
    if (d_fwd_cm != NULL) { *d_fwd_cm = df; }
    if (d_th_rad != NULL) {
        float da = (alpha * g_ang) / lever_cm;
        float max_da = max_step_cm / lever_cm;
        if (da > max_da) { da = max_da; }
        else if (da < -max_da) { da = -max_da; }
        *d_th_rad = da;
    }
    return true;
}

/* ---- wall re-localization ------------------------------------------------ */
#define TOF_SIN_DIAG 0.70710678f     /* sin 45 deg: the diagonals point +-45 deg, TOF_MOUNT_ANGLE_RAD */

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
