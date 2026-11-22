/* Smooth Transition Arc builder: converts a waypoint polyline into an
 * equally spaced path table whose corners are circular fillet arcs (G1
 * continuous, constant curvature per corner - a constant-curvature arc keeps
 * the lateral acceleration exactly at v^2/R, which a quadratic Bezier does
 * not). Static buffers only, no dynamic allocation.
 *
 * A 90 deg corner with radius R has tangent length t = R; a 45 deg corner
 * t = R * tan(22.5 deg) = 0.41 R. Where the adjacent legs are too short the
 * radius shrinks (t is capped by the free length of each leg) so the arc
 * never crosses a neighbouring corner. R = 8.0 cm needs legs >= 16 cm for a
 * 90 deg corner: the fillet stays inside the 16.8 cm grid cell.
 */
#ifndef PATH_SMOOTH_H
#define PATH_SMOOTH_H

#include <stdbool.h>
#include <stdint.h>

#include "golden_path.h"

#define PATH_SMOOTH_MAX_WP   128U  /* waypoints in */
#define PATH_SMOOTH_MAX_PTS  512U  /* samples out */
#define PATH_SMOOTH_MAX_CKPT 32U

typedef struct {
    path_pt_t pts[PATH_SMOOTH_MAX_PTS];
    uint8_t   vmax_cms[PATH_SMOOTH_MAX_PTS];
    uint16_t  ckpt_s_mm[PATH_SMOOTH_MAX_CKPT];
    path_t    path;              /* view over the buffers above */
    uint8_t   n_ckpt;
} path_smooth_t;

/* Build the sampled path. wp is the polyline in mm (as in golden_path_data.c),
 * ckpt_idx lists waypoint indices (ascending) that become resume checkpoints;
 * a corner checkpoint lands mid-arc. Arc samples get vmax = sqrt(A_LAT_MAX *
 * R_eff) baked in; the live ALAT limit in path_vmax_at() applies on top.
 * false: arguments invalid, polyline degenerate, or the buffers overflow. */
bool path_smooth_build(path_smooth_t *out, const path_pt_t *wp, uint16_t n_wp,
                       uint16_t step_mm, float radius_cm,
                       const uint8_t *ckpt_idx, uint8_t n_ckpt);

#endif /* PATH_SMOOTH_H */
