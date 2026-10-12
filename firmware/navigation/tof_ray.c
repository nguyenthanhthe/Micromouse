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

        if (fabsf(atan2f(lateral, along)) <= TOF_HALF_FOV_RAD + half_width + CONE_SLACK_RAD &&
            r >= nearest - TOF_STATIC_TOL_CM && r <= nearest + CUBE_DIAG_CM + TOF_STATIC_TOL_CM) {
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
