#include "vel_profile.h"

#include <math.h>

#include "robot_config.h"

#define HORIZON_CM 45.0f

float vel_profile_limit(const path_t *path, float s_cm, float v_cruise, float decel,
                        float a_lat_cms2)
{
    if (path == NULL || path->step_mm == 0U) {
        return v_cruise;
    }
    if (!(a_lat_cms2 > 0.0f)) {
        a_lat_cms2 = 0.0f;                   /* NaN in, term off */
    }
    float step = (float)path->step_mm * 0.1f;
    if (step < 0.1f) {
        step = 0.1f;
    }
    float length = path_length_cm(path);
    float v = v_cruise;

    for (float d = 0.0f; d <= HORIZON_CM && s_cm + d <= length; d += step) {
        float v_pt = path_vmax_at(path, s_cm + d, a_lat_cms2);
        float reach = sqrtf(v_pt * v_pt + 2.0f * decel * d);
        if (reach < v) {
            v = reach;
        }
    }
    /* Arrive at the end of the path at crawl speed, never stall short of it. */
    float remaining = length - s_cm;
    if (remaining < 0.0f) {
        remaining = 0.0f;
    }
    float stop = sqrtf(MIN_SPEED_CMS * MIN_SPEED_CMS + 2.0f * decel * remaining);
    if (stop < v) {
        v = stop;
    }
    return v;
}

float vel_profile_ramp(float v_now, float v_target, float accel, float decel, float dt)
{
    if (v_target > v_now) {
        v_now += accel * dt;
        return v_now > v_target ? v_target : v_now;
    }
    v_now -= decel * dt;
    return v_now < v_target ? v_target : v_now;
}
