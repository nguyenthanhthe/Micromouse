/* Trapezoidal speed profile along a stored path. */
#ifndef VEL_PROFILE_H
#define VEL_PROFILE_H

#include "golden_path.h"

/* Highest speed allowed at arc length s such that every curvature limit
 * ahead (table vmax and the lateral limit a_lat_cms2), and the stop at the
 * end of the path, can still be met at `decel`. a_lat_cms2 <= 0 disables the
 * lateral term. */
float vel_profile_limit(const path_t *path, float s_cm, float v_cruise, float decel,
                        float a_lat_cms2);

/* Move v_now toward v_target without exceeding accel/decel. */
float vel_profile_ramp(float v_now, float v_target, float accel, float decel, float dt);

#endif
