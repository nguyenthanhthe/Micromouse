/* C bridge to the C++17 A* grid planner (extern "C" boundary of the hybrid
 * build). The app calls this from the main loop only - never from the 1 kHz
 * control ISR.
 *
 * Frame: ARENA cm. x 0..180, y 0..120. Start-frame coordinates convert with
 * arena = start + g_path_origin_arena (0.1f * mm).
 */
#ifndef NAV_BRIDGE_H
#define NAV_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NAV_ARENA_W_CM        180.0f
#define NAV_ARENA_H_CM        120.0f
#define NAV_INFLATE_CM        5.5f   /* car half-width 4.1 cm + 1.4 cm nose-turn & ToF margin */
#define NAV_INFLATE_TIGHT_CM  4.4f   /* fallback inflation when normal margin seals a gap */
#define NAV_CUBE_HALF_CM      5.0f   /* the static cubes are 10 x 10 cm */
#define NAV_TOF_MARK_CM       7.0f   /* legacy raw-hit disc radius */
#define NAV_GOAL_INSIDE_Y_CM  8.0f   /* a free row above the inflated south edge */
#define NAV_FINISH_X_MIN_CM   126.5f /* O5 finish band left limit (120 + margin) */
#define NAV_FINISH_X_MAX_CM   173.5f /* O5 finish band right limit (180 - margin) */
#define NAV_MAX_WP            128    /* == astar::kMaxWaypoints (checked in nav_bridge.cpp) */

typedef struct {
    uint8_t n;
    float   x_cm[NAV_MAX_WP];
    float   y_cm[NAV_MAX_WP];
} nav_waypoints_t;

/* Clear the occupancy map: arena borders and the middle of the U (inflated by
 * NAV_INFLATE_CM), then re-rasterize the 17 published static cubes. Call at every fresh
 * begin_run; dynamic ToF markings accumulate on top until the next reset. */
void nav_grid_reset(void);

/* Block one square obstacle (static cube), inflation added here. */
void nav_grid_block_cube_cm(float cx_cm, float cy_cm);

/* Mark a dynamic obstacle from one raw ToF surface hit (legacy API). */
void nav_grid_mark_tof_cm(float hit_x_cm, float hit_y_cm);

/* Mark a random 10x10 cm cube at its estimated centre (arena cm). Merges with
 * an existing mark within 15 cm (30% EMA) so repeated ToF hits refine instead
 * of smearing a wall across the corridor. */
void nav_grid_mark_random_cm(float cx_cm, float cy_cm);

/* True when a ToF surface hit (arena cm) lands on a recorded random cube. */
bool nav_grid_explains_random_cm(float hit_x_cm, float hit_y_cm);

/* True when (ax_cm, ay_cm) stays inside the U-shaped arena by at least margin_cm. */
bool nav_grid_in_arena_cm(float ax_cm, float ay_cm, float margin_cm);

/* A* from start to single goal (arena cm). Main loop only. */
bool nav_grid_plan_cm(float sx_cm, float sy_cm, float gx_cm, float gy_cm,
                      nav_waypoints_t *out);

/* Multi-goal A* from start to any clear chute across the O5 finish line
 * (x in [NAV_FINISH_X_MIN_CM, NAV_FINISH_X_MAX_CM]), exiting straight to finish_y_cm.
 * Retries with NAV_INFLATE_TIGHT_CM if normal inflation finds no route. Main loop only. */
bool nav_grid_plan_finish_cm(float sx_cm, float sy_cm, float finish_y_cm,
                             nav_waypoints_t *out);

/* RAM the planner owns (occupancy + scratch union), for $STAT telemetry. */
uint16_t nav_grid_ram_bytes(void);

#ifdef __cplusplus
}
#endif

#endif /* NAV_BRIDGE_H */
