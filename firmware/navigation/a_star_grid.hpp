/* Dynamic A* grid planner - C++17, no heap, no RTTI, no exceptions, no virtuals.
 *
 * Grid: the whole 180 x 120 cm arena plus a 10 cm apron, at 2 cm per cell
 * (100 x 70 = 7000 cells). All search state lives in one static union Scratch
 * (~35 KB, the pattern inherited from justmangoou/micromouse planner.h: the
 * A* cost array and the post-processing buffers never live at the same time).
 * The open list is a Dial bucket queue: edge costs are 10 (straight) / 14
 * (diagonal) and the octile heuristic keeps every live f value inside a
 * 64-bucket window around the scan pointer, so the queue needs no heap and
 * can never overflow - unlike the binary-heap-with-drop scheme of the
 * reference implementation the search stays complete.
 *
 * Threads/isr: plan() is main-loop only (called from app_fsm when the car is
 * stopped in front of an obstacle). Never call it from control_task_tick().
 */
#ifndef A_STAR_GRID_HPP
#define A_STAR_GRID_HPP

#include <cstdint>

namespace astar {

constexpr int   kGridNX    = 100;      /* x = -10 .. 190 cm */
constexpr int   kGridNY    = 70;       /* y = -10 .. 130 cm */
constexpr int   kCells     = kGridNX * kGridNY;
constexpr float kCellCm    = 2.0f;
constexpr float kX0Cm      = -10.0f;   /* arena frame: 0 .. 180 cm */
constexpr float kY0Cm      = -10.0f;   /* arena frame: 0 .. 120 cm */
constexpr float kArenaWCm  = 180.0f;
constexpr float kArenaHCm  = 120.0f;
constexpr int   kMaxWaypoints = 128;   /* polyline out, incl. both end points */

struct Waypoints {
    uint8_t n;
    float   x_cm[kMaxWaypoints];
    float   y_cm[kMaxWaypoints];
};

class Planner {
public:
    Planner() = default;

    /* Clear the occupancy map and block everything outside the arena
     * rectangle (no inflation: the caller adds its own margin). */
    void reset(void);

    /* Block every cell whose centre lies inside the axis-aligned rectangle
     * (centre cx/cy, half extents). */
    void blockRectCm(float cx, float cy, float half_w_cm, float half_h_cm);

    /* Block every cell whose centre lies within r_cm of (cx, cy). */
    void blockDiscCm(float cx, float cy, float r_cm);

    /* Block a band of cells whose centres are within inflate_cm of any
     * arena edge - the robot half-width margin. */
    void blockArenaBorderCm(float inflate_cm);

    /* A* from (sx, sy) to (gx, gy), cm, arena frame. On success out receives
     * the pulled polyline: the exact start point, the corner cell centres,
     * and the exact goal point. Bounded: expansion budget, LOS budget and a
     * waypoint cap all fail the plan instead of looping. Does not mutate occ_. */
    bool plan(float sx_cm, float sy_cm, float gx_cm, float gy_cm, Waypoints &out);

    /* Multi-goal A* from (sx, sy) to any free cell on the horizontal segment
     * x in [gx_min_cm, gx_max_cm] at y = gy_cm (e.g. the entire O5 finish line). */
    bool planToBand(float sx_cm, float sy_cm, float gx_min_cm, float gx_max_cm,
                    float gy_cm, Waypoints &out);

    /* Read-only occupancy probe (host tests, telemetry). */
    bool blockedCellPublic(int ix, int iy) const { return blocked(ix, iy); }

private:
    struct Search {
        uint16_t g[kCells];      /* cost so far, 0xFFFF = unvisited   */
        uint16_t nxt[kCells];    /* bucket-queue links, 0xFFFF = none */
        uint8_t  state[kCells];  /* bits 0..1: fresh/open/closed; bits 2..7: clearance cm */
        uint16_t heads[64];      /* Dial buckets, f & 63              */
    };

    /* The search buffer must stay inside the ~36 KB RAM budget agreed for
     * the planner (zero dynamic allocation). Extraction reuses s.nxt[]
     * once the open list is dead so Search::g[] is never overwritten. */
    static_assert(sizeof(Search) <= 36u * 1024u,
                  "A* search state exceeds the 36 KB RAM budget");
    static_assert(kCells >= kGridNX + kGridNY,
                  "nxt[] must hold the worst-case extracted cell path");

    bool blocked(int ix, int iy) const;
    void setBlocked(int ix, int iy);
    int  cellIndex(int ix, int iy) const { return iy * kGridNX + ix; }
    void buildClearanceField(void);
    bool findNearestFree(int ix, int iy, int max_r, int &ox, int &oy) const;
    bool lineOfSight(int ax, int ay, int bx, int by, int min_clr, int &budget) const;
    bool planImpl(int sx, int sy, int gx0, int gx1, int gy,
                  float sx_cm, float sy_cm, float gx_cm, float gy_cm,
                  bool exact_goal, Waypoints &out);

    uint8_t  occ_[(kCells + 7) / 8];     /* persistent occupancy, 875 B */
    Search   scratch_;
};

}  // namespace astar

#endif /* A_STAR_GRID_HPP */
