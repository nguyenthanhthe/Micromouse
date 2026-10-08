#include "pure_pursuit.h"

#include <math.h>

#define SEARCH_BACK_CM    12.0f   /* room to re-acquire after a guard back-off */
#define SEARCH_AHEAD_CM   25.0f
#define DONE_TOLERANCE_CM 1.0f

void pure_pursuit_set_path(pure_pursuit_t *pp, const path_t *path, const pose_t *pose, float s_hint, float window_cm)
{
    pp->path = path;
    pp->s = path_project(path, pose->x, pose->y, s_hint - window_cm, s_hint + window_cm, 0);
}

void pure_pursuit_update(pure_pursuit_t *pp, const pose_t *pose, float lookahead_cm, pure_pursuit_out_t *out)
{
    const path_t *path = pp->path;
    float length = path_length_cm(path);
    float tx, ty;

    pp->s = path_project(path, pose->x, pose->y, pp->s - SEARCH_BACK_CM, pp->s + SEARCH_AHEAD_CM, &out->cross_track);

    /* Lookahead point; past the end, keep aiming along the final tangent so
     * the robot drives straight through the finish instead of hooking. */
    float s_target = pp->s + lookahead_cm;
    if (s_target <= length) {
        path_point_at(path, s_target, &tx, &ty);
    } else {
        float th = path_heading_at(path, length);
        path_point_at(path, length, &tx, &ty);
        tx += (s_target - length) * cosf(th);
        ty += (s_target - length) * sinf(th);
    }

    float dx = tx - pose->x, dy = ty - pose->y;
    float c = cosf(pose->th), s = sinf(pose->th);
    float xl = c * dx + s * dy;
    float yl = -s * dx + c * dy;
    float d2 = xl * xl + yl * yl;

    out->curvature = d2 > 1.0f ? 2.0f * yl / d2 : 0.0f;
    out->heading_err = atan2f(yl, xl);
    out->s = pp->s;
    out->remaining = length - pp->s;
    out->done = out->remaining <= DONE_TOLERANCE_CM;
}
