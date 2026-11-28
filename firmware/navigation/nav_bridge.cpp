/* extern "C" bridge between the C app layer and the C++17 A* planner.
 * Nothing here allocates, throws, or touches the HAL. */
#include "nav_bridge.h"

#include <cmath>

#include "a_star_grid.hpp"

static_assert(NAV_MAX_WP == (int)astar::kMaxWaypoints,
              "nav_bridge.h and a_star_grid.hpp disagree on the waypoint cap");
static_assert(sizeof(nav_waypoints_t) == sizeof(astar::Waypoints),
              "nav_bridge.h and a_star_grid.hpp disagree on the waypoint layout");

namespace {

constexpr uint8_t kMaxStatic = 24u;
constexpr uint8_t kMaxRandom = 8u;
constexpr uint8_t kMaxRawTof = 16u;
constexpr float   kMergeDistCm = 15.0f;
constexpr float   kExplainDistCm = 11.0f;

astar::Planner g_grid;
float   s_static[kMaxStatic][2];
uint8_t s_n_static;
float   s_random[kMaxRandom][2];
uint8_t s_n_random;
float   s_raw_tof[kMaxRawTof][2];
uint8_t s_n_raw_tof;

void rebuildGrid(float inflate_cm)
{
    g_grid.reset();
    g_grid.blockArenaBorderCm(inflate_cm);
    /* The middle of the U: a shortcut through it scores nothing (rule 4). */
    g_grid.blockRectCm(90.0f, 30.0f, 30.0f + inflate_cm, 30.0f + inflate_cm);
    for (uint8_t i = 0; i < s_n_static; i++) {
        g_grid.blockRectCm(s_static[i][0], s_static[i][1],
                           NAV_CUBE_HALF_CM + inflate_cm, NAV_CUBE_HALF_CM + inflate_cm);
    }
    const float h_rand = NAV_CUBE_HALF_CM + inflate_cm;
    for (uint8_t i = 0; i < s_n_random; i++) {
        g_grid.blockRectCm(s_random[i][0], s_random[i][1], h_rand, h_rand);
    }
    for (uint8_t i = 0; i < s_n_raw_tof; i++) {
        g_grid.blockDiscCm(s_raw_tof[i][0], s_raw_tof[i][1], NAV_TOF_MARK_CM);
    }
}

}  // namespace

extern "C" {

void nav_grid_reset(void)
{
    s_n_static = 0u;
    s_n_random = 0u;
    s_n_raw_tof = 0u;
    rebuildGrid(NAV_INFLATE_CM);
}

void nav_grid_block_cube_cm(float cx_cm, float cy_cm)
{
    if (s_n_static < kMaxStatic) {
        s_static[s_n_static][0] = cx_cm;
        s_static[s_n_static][1] = cy_cm;
        s_n_static++;
    }
    g_grid.blockRectCm(cx_cm, cy_cm, NAV_CUBE_HALF_CM + NAV_INFLATE_CM,
                       NAV_CUBE_HALF_CM + NAV_INFLATE_CM);
}

void nav_grid_mark_tof_cm(float hit_x_cm, float hit_y_cm)
{
    if (s_n_raw_tof < kMaxRawTof) {
        s_raw_tof[s_n_raw_tof][0] = hit_x_cm;
        s_raw_tof[s_n_raw_tof][1] = hit_y_cm;
        s_n_raw_tof++;
    }
    g_grid.blockDiscCm(hit_x_cm, hit_y_cm, NAV_TOF_MARK_CM);
}

void nav_grid_mark_random_cm(float cx_cm, float cy_cm)
{
    if (!(cx_cm == cx_cm) || !(cy_cm == cy_cm)) {
        return;
    }
    for (uint8_t i = 0; i < s_n_random; i++) {
        float dx = cx_cm - s_random[i][0];
        float dy = cy_cm - s_random[i][1];
        if (dx * dx + dy * dy <= kMergeDistCm * kMergeDistCm) {
            /* ponytail: 30% EMA refines cube centre without smearing repeated ToF hits */
            s_random[i][0] += 0.30f * dx;
            s_random[i][1] += 0.30f * dy;
            rebuildGrid(NAV_INFLATE_CM);
            return;
        }
    }
    if (s_n_random < kMaxRandom) {
        s_random[s_n_random][0] = cx_cm;
        s_random[s_n_random][1] = cy_cm;
        s_n_random++;
        const float h_rand = NAV_CUBE_HALF_CM + NAV_INFLATE_CM;
        g_grid.blockRectCm(cx_cm, cy_cm, h_rand, h_rand);
    }
}

bool nav_grid_explains_random_cm(float hit_x_cm, float hit_y_cm)
{
    for (uint8_t i = 0; i < s_n_random; i++) {
        float dx = hit_x_cm - s_random[i][0];
        float dy = hit_y_cm - s_random[i][1];
        if (dx * dx + dy * dy <= kExplainDistCm * kExplainDistCm) {
            return true;
        }
    }
    return false;
}

bool nav_grid_in_arena_cm(float ax_cm, float ay_cm, float margin_cm)
{
    if (ax_cm < margin_cm || ax_cm > NAV_ARENA_W_CM - margin_cm ||
        ay_cm > NAV_ARENA_H_CM - margin_cm || ay_cm < -25.0f) {
        return false;
    }
    if (ax_cm > 60.0f - margin_cm && ax_cm < 120.0f + margin_cm && ay_cm < 60.0f + margin_cm) {
        return false;
    }
    return true;
}

bool nav_grid_plan_cm(float sx_cm, float sy_cm, float gx_cm, float gy_cm,
                      nav_waypoints_t *out)
{
    if (out == nullptr) {
        return false;
    }
    astar::Waypoints &wp = reinterpret_cast<astar::Waypoints &>(*out);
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

bool nav_grid_plan_finish_cm(float sx_cm, float sy_cm, float finish_y_cm,
                             nav_waypoints_t *out)
{
    if (out == nullptr || !(sx_cm == sx_cm) || !(sy_cm == sy_cm) || !(finish_y_cm == finish_y_cm)) {
        return false;
    }
    astar::Waypoints &wp = reinterpret_cast<astar::Waypoints &>(*out);
    const float in = NAV_GOAL_INSIDE_Y_CM;
    const bool s_out = sy_cm < in;
    const bool g_out = finish_y_cm < in;

    if (s_out && g_out && sx_cm >= 120.0f && sx_cm <= NAV_ARENA_W_CM) {
        wp.x_cm[0] = sx_cm;
        wp.y_cm[0] = sy_cm;
        wp.x_cm[1] = sx_cm;
        wp.y_cm[1] = finish_y_cm;
        wp.n = 2U;
        return true;
    }
    bool ok = g_grid.planToBand(sx_cm, s_out ? in : sy_cm,
                                NAV_FINISH_X_MIN_CM, NAV_FINISH_X_MAX_CM, in, wp);
    if (!ok) {
        rebuildGrid(NAV_INFLATE_TIGHT_CM);
        ok = g_grid.planToBand(sx_cm, s_out ? in : sy_cm,
                               NAV_FINISH_X_MIN_CM, NAV_FINISH_X_MAX_CM, in, wp);
        rebuildGrid(NAV_INFLATE_CM);
    }
    if (!ok || wp.n + 2 > NAV_MAX_WP) {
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
        wp.x_cm[wp.n] = wp.x_cm[wp.n - 1];
        wp.y_cm[wp.n] = finish_y_cm;
        wp.n++;
    }
    return true;
}

uint16_t nav_grid_ram_bytes(void)
{
    return (uint16_t)sizeof(g_grid);
}

}  // extern "C"
