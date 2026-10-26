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
    return g_grid.plan(sx_cm, sy_cm, gx_cm, gy_cm,
                       reinterpret_cast<astar::Waypoints &>(*out));
}

uint16_t nav_grid_ram_bytes(void)
{
    return (uint16_t)sizeof(g_grid);
}

}  // extern "C"
