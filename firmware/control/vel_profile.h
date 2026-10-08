/* Trapezoidal speed profile along a stored path. */
#ifndef VEL_PROFILE_H
#define VEL_PROFILE_H

#include "path_library_9cases.h"

/* Highest speed allowed at arc length s such that every curvature limit
 * ahead, and the stop at the end of the path, can still be met at `decel`. */
float vel_profile_limit(const path_t *path, float s_cm, float v_cruise, float decel);

/* Move v_now toward v_target without exceeding accel/decel. */
float vel_profile_ramp(float v_now, float v_target, float accel, float decel, float dt);

#endif
