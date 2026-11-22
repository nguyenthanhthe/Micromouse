/* extern "C" bridge between the C app layer and the C++17 A* planner.
 * Nothing here allocates, throws, or touches the HAL. */
#include "nav_bridge.h"

#include "a_star_grid.hpp"

static_assert(NAV_MAX_WP == (int)astar::kMaxWaypoints,
              "nav_bridge.h and a_star_grid.hpp disagree on the waypoint cap");
static_assert(sizeof(nav_waypoints_t) == sizeof(astar::Waypoints),
              "nav_bridge.h and a_star_grid.hpp disagree on the waypoint layout");

static astar::Planner g_grid;

extern "C" {

void nav_grid_reset(void)
{
    g_grid.reset();
    g_grid.blockArenaBorderCm(NAV_INFLATE_CM);
    /* The middle of the U: a shortcut through it scores nothing (rule 4). */
    g_grid.blockRectCm(90.0f, 30.0f, 30.0f + NAV_INFLATE_CM, 30.0f + NAV_INFLATE_CM);
}

void nav_grid_block_cube_cm(float cx_cm, float cy_cm)
{
    g_grid.blockRectCm(cx_cm, cy_cm, NAV_CUBE_HALF_CM + NAV_INFLATE_CM,
                       NAV_CUBE_HALF_CM + NAV_INFLATE_CM);
}

void nav_grid_mark_tof_cm(float hit_x_cm, float hit_y_cm)
{
    g_grid.blockDiscCm(hit_x_cm, hit_y_cm, NAV_TOF_MARK_CM);
}

bool nav_grid_plan_cm(float sx_cm, float sy_cm, float gx_cm, float gy_cm,
                      nav_waypoints_t *out)
{
    if (out == nullptr) {
        return false;
    }
    /* The layouts are identical (static_assert above), but go through the
     * astar type anyway so the compiler sees one type. */
    astar::Waypoints &wp = reinterpret_cast<astar::Waypoints &>(*out);
    /* The start and finish lines are open floor, but the grid walls off y < 0
     * and the inflated south edge. A point on that side is joined by a straight
     * leg from the first free row on the same x. */
    const float in = NAV_GOAL_INSIDE_Y_CM;
    const bool s_out = sy_cm < in, g_out = gy_cm < in;

    if (s_out && g_out && sx_cm >= 120.0f) {
        wp.x_cm[0] = sx_cm;                  /* already past that row: straight out */
        wp.y_cm[0] = sy_cm;
        wp.x_cm[1] = gx_cm;
        wp.y_cm[1] = gy_cm;
        wp.n = 2U;
        return true;
    }
    if (!g_grid.plan(sx_cm, s_out ? in : sy_cm, gx_cm, g_out ? in : gy_cm, wp) || wp.n + 2 > NAV_MAX_WP) {
        return false;
    }
    if (s_out) {
        for (int i = wp.n; i > 0; i--) {
            wp.x_cm[i] = wp.x_cm[i - 1];
            wp.y_cm[i] = wp.y_cm[i - 1];
        }
        wp.x_cm[0] = sx_cm;
        wp.y_cm[0] = sy_cm;
        wp.n++;
    }
    if (g_out) {
        wp.x_cm[wp.n] = gx_cm;
        wp.y_cm[wp.n] = gy_cm;
        wp.n++;
    }
    return true;
}

uint16_t nav_grid_ram_bytes(void)
{
    return (uint16_t)sizeof(g_grid);
}

}  // extern "C"
