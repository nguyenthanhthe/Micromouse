#include "pure_pursuit.h"

#include <math.h>

#include "params.h"

#define SEARCH_BACK_CM    12.0f   /* room to re-acquire after a guard back-off */
#define SEARCH_AHEAD_CM   25.0f
#define DONE_TOLERANCE_CM 1.0f
#define KAPPA_MAX_1CM     2.0f    /* sanity cap: never command a radius under 0.5 cm */
#define V_FLOOR_CMS       10.0f   /* clamp speed: below this the wheel loop owns the turn */

void pure_pursuit_update(pure_pursuit_t *pp, const pose_t *pose, float lookahead_cm,
                         float v_cms, pure_pursuit_out_t *out)
{
    const path_t *path = pp->path;
    float length = path_length_cm(path);
    float tx, ty;
    params_t ps;

    params_snapshot(&ps);

    pp->s = path_project(path, pose->x, pose->y, pp->s - SEARCH_BACK_CM, pp->s + SEARCH_AHEAD_CM, &out->cross_track);

    /* Signed cross-track (cm, + = robot left of the path) from the path
     * tangent at the projection point. */
    float px, py;
    path_point_at(path, pp->s, &px, &py);
    float thp = path_heading_at(path, pp->s);
    float e_signed = -(pose->x - px) * sinf(thp) + (pose->y - py) * cosf(thp);
    out->xte_signed = e_signed;
    out->cross_track = fabsf(e_signed);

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

    /* Cross-track feedback: pull the aim point toward the path by XTEK * e.
     * Running wide out of a fast corner means the car sits outside the path,
     * so e pushes the aim point back inside and the car cuts in. On a
     * straight this is equivalent to shrinking the lookahead by
     * sqrt(1 + XTEK). XTEK = 0 restores plain pure pursuit. NaN propagates
     * into d2, fails the d2 > 1 test and yields zero curvature. */
    float kappa = 0.0f;
    if (d2 > 1.0f) {
        kappa = 2.0f * (yl - ps.xte_k * e_signed) / d2;
    }

    /* Lateral acceleration cap: the commanded curvature may never demand
     * more than a_lat = v^2 * kappa at the current speed, so the steering
     * stays inside what the tyres and the wheel-speed loops can follow. */
    float v_ref = v_cms > V_FLOOR_CMS ? v_cms : V_FLOOR_CMS;
    float k_max = KAPPA_MAX_1CM;
    if (ps.a_lat_cms2 > 1.0f) {
        float k_lat = ps.a_lat_cms2 / (v_ref * v_ref);

        if (k_lat < k_max) {
            k_max = k_lat;
        }
    }
    if (!(kappa == kappa)) {
        kappa = 0.0f;
    } else if (kappa > k_max) {
        kappa = k_max;
    } else if (kappa < -k_max) {
        kappa = -k_max;
    }

    out->curvature = kappa;
    out->heading_err = atan2f(yl, xl);
    out->s = pp->s;
    out->remaining = length - pp->s;
    out->done = out->remaining <= DONE_TOLERANCE_CM;
}
