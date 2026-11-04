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

#define NAV_ARENA_W_CM   180.0f
#define NAV_ARENA_H_CM   120.0f
#define NAV_INFLATE_CM   4.0f       /* robot half-width margin around obstacles */
#define NAV_CUBE_HALF_CM 5.0f       /* the static cubes are 10 x 10 cm */
#define NAV_TOF_MARK_CM  7.0f       /* disc marked for one unknown ToF hit */
#define NAV_GOAL_INSIDE_Y_CM 8.0f   /* a free row above the inflated south edge */
#define NAV_MAX_WP       128        /* == astar::kMaxWaypoints (checked in nav_bridge.cpp) */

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

/* Mark a dynamic obstacle from one unexplained ToF hit (disc, inflation
 * baked into NAV_TOF_MARK_CM). */
void nav_grid_mark_tof_cm(float hit_x_cm, float hit_y_cm);

/* A* from start to goal (arena cm). On success out receives the pulled
 * polyline (exact start, corner cell centres, exact goal). false = no route
 * or any bounded budget overflow - the caller keeps its previous behaviour
 * (recovery). A start or goal below the first free row joins the route through
 * the point at NAV_GOAL_INSIDE_Y_CM on the same x. Main loop only. */
bool nav_grid_plan_cm(float sx_cm, float sy_cm, float gx_cm, float gy_cm,
                      nav_waypoints_t *out);

/* RAM the planner owns (occupancy + scratch union), for $STAT telemetry. */
uint16_t nav_grid_ram_bytes(void);

#ifdef __cplusplus
}
#endif

#endif /* NAV_BRIDGE_H */
