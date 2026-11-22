/* Dynamic A* grid planner - implementation. See a_star_grid.hpp.
 *
 * Search discipline (firmware constraint 3): bounded everywhere. The A*
 * expansion loop is capped, the string-pulling line-of-sight budget is
 * capped, and every overflow fails the plan instead of looping - the caller
 * then falls back to the recovery state, exactly as before the planner
 * existed.
 */
#include "a_star_grid.hpp"

#include <cmath>
#include <cstring>

namespace astar {
namespace {

constexpr uint16_t kNil        = 0xFFFFu;
constexpr uint16_t kGUnvisited = 0xFFFFu;
constexpr uint8_t  kOpen       = 1u;
constexpr uint8_t  kClosed     = 2u;

constexpr int kCostStraight = 10;    /* 2 cm, in fixed "deci-cell" units */
constexpr int kCostDiagonal = 14;
constexpr int kBucketCount  = 64;    /* Dial window, power of two */
constexpr int kBucketMask   = kBucketCount - 1;
/* Max f rise from one expansion: h consistency bounds the octile increase by
 * the edge cost, so a diagonal step directly away from the goal rises by
 * 2 x 14. Defensive bound only - a violation means corrupted state. */
constexpr int kFMaxRise = 2 * kCostDiagonal;
/* Scan ceiling: g <= 14 * (NX + NY) and h likewise, so f stays below twice
 * that. Empty buckets cost one comparison each. */
constexpr int kMaxF        = 2 * kCostDiagonal * (kGridNX + kGridNY);
constexpr int kExpandBudget = 20000;   /* expansions per plan, ~3x node count */
constexpr int kLosBudget     = 60000;  /* cell samples per plan */
constexpr int kExtractCap    = kGridNX + kGridNY;
constexpr float kLosStepCm   = 0.5f;   /* min step rule: >= 0.1 cm */

int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Octile heuristic in the 10/14 cost space. Consistent for the 8-connected
 * uniform grid, so a closed cell never re-opens and the Dial scan stays
 * monotone. */
int octileH(int ix, int iy, int gx, int gy)
{
    int dx = ix > gx ? ix - gx : gx - ix;
    int dy = iy > gy ? iy - gy : gy - iy;
    int mn = dx < dy ? dx : dy;
    return kCostStraight * (dx + dy) - (2 * kCostStraight - kCostDiagonal) * mn;
}

}  // namespace

void Planner::reset(void)
{
    std::memset(occ_, 0, sizeof(occ_));

    /* Everything outside the arena rectangle: cell centres with
     * x < 0 or x > 180 or y < 0 or y > 120 (cm). */
    for (int iy = 0; iy < kGridNY; iy++) {
        for (int ix = 0; ix < kGridNX; ix++) {
            float x = kX0Cm + kCellCm * (float)ix;
            float y = kY0Cm + kCellCm * (float)iy;
            if (x < 0.0f || x > kArenaWCm || y < 0.0f || y > kArenaHCm) {
                setBlocked(ix, iy);
            }
        }
    }
}

void Planner::setBlocked(int ix, int iy)
{
    if (ix < 0 || ix >= kGridNX || iy < 0 || iy >= kGridNY) {
        return;
    }
    int i = cellIndex(ix, iy);
    occ_[i >> 3] |= (uint8_t)(1u << (i & 7));
}

bool Planner::blocked(int ix, int iy) const
{
    if (ix < 0 || ix >= kGridNX || iy < 0 || iy >= kGridNY) {
        return true;                         /* outside the grid is a wall */
    }
    int i = cellIndex(ix, iy);
    return (occ_[i >> 3] & (uint8_t)(1u << (i & 7))) != 0u;
}

void Planner::blockRectCm(float cx, float cy, float half_w_cm, float half_h_cm)
{
    if (!(half_w_cm >= 0.0f) || !(half_h_cm >= 0.0f)) {
        return;
    }
    int x0 = clampi((int)(((cx - half_w_cm) - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int x1 = clampi((int)(((cx + half_w_cm) - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int y0 = clampi((int)(((cy - half_h_cm) - kY0Cm) / kCellCm), 0, kGridNY - 1);
    int y1 = clampi((int)(((cy + half_h_cm) - kY0Cm) / kCellCm), 0, kGridNY - 1);
    for (int iy = y0; iy <= y1; iy++) {
        for (int ix = x0; ix <= x1; ix++) {
            float x = kX0Cm + kCellCm * (float)ix;
            float y = kY0Cm + kCellCm * (float)iy;
            if (x >= cx - half_w_cm && x <= cx + half_w_cm &&
                y >= cy - half_h_cm && y <= cy + half_h_cm) {
                setBlocked(ix, iy);
            }
        }
    }
}

void Planner::blockDiscCm(float cx, float cy, float r_cm)
{
    if (!(r_cm >= 0.0f)) {
        return;
    }
    int x0 = clampi((int)(((cx - r_cm) - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int x1 = clampi((int)(((cx + r_cm) - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int y0 = clampi((int)(((cy - r_cm) - kY0Cm) / kCellCm), 0, kGridNY - 1);
    int y1 = clampi((int)(((cy + r_cm) - kY0Cm) / kCellCm), 0, kGridNY - 1);
    float r2 = r_cm * r_cm;
    for (int iy = y0; iy <= y1; iy++) {
        for (int ix = x0; ix <= x1; ix++) {
            float dx = kX0Cm + kCellCm * (float)ix - cx;
            float dy = kY0Cm + kCellCm * (float)iy - cy;
            if (dx * dx + dy * dy <= r2) {
                setBlocked(ix, iy);
            }
        }
    }
}

void Planner::blockArenaBorderCm(float inflate_cm)
{
    /* A band of thickness inflate_cm just inside each arena edge. Cells
     * outside the arena are already blocked by reset(), so only the
     * inside band is added here. */
    const float t = inflate_cm;
    const float hw = kArenaWCm * 0.5f;   /* 90 cm: spans x = 0 .. 180 */
    const float hh = kArenaHCm * 0.5f;   /* 60 cm: spans y = 0 .. 120 */

    blockRectCm(hw, 0.0f, hw, t);                /* south edge, y = 0   */
    blockRectCm(hw, kArenaHCm, hw, t);           /* north edge, y = 120 */
    blockRectCm(0.0f, hh, t, hh);                /* west edge,  x = 0   */
    blockRectCm(kArenaWCm, hh, t, hh);           /* east edge,  x = 180 */
}

/* March the segment at kLosStepCm and reject if any sample falls in a blocked
 * cell. The bitmap is already inflated by the caller's robot margin, which
 * dominates the half-cell aliasing of point sampling. budget: shared sample
 * allowance for the whole plan. */
bool Planner::lineOfSight(int ax, int ay, int bx, int by, int &budget)
{
    float x0 = kX0Cm + kCellCm * (float)ax;
    float y0 = kY0Cm + kCellCm * (float)ay;
    float x1 = kX0Cm + kCellCm * (float)bx;
    float y1 = kY0Cm + kCellCm * (float)by;
    float dx = x1 - x0, dy = y1 - y0;
    float dist = sqrtf(dx * dx + dy * dy);
    int n = (int)(dist / kLosStepCm) + 1;
    if (n > 800) {
        n = 800;                             /* longest possible span ~ 200 cm */
    }
    float step_x = dist > 0.0f ? dx / dist * kLosStepCm : 0.0f;
    float step_y = dist > 0.0f ? dy / dist * kLosStepCm : 0.0f;
    float x = x0, y = y0;
    for (int k = 0; k <= n; k++) {
        if (budget <= 0) {
            return false;
        }
        budget--;
        int ix = (int)((x - kX0Cm) / kCellCm);
        int iy = (int)((y - kY0Cm) / kCellCm);
        if (blocked(ix, iy)) {
            return false;
        }
        x += step_x;
        y += step_y;
    }
    return true;
}

bool Planner::plan(float sx_cm, float sy_cm, float gx_cm, float gy_cm, Waypoints &out)
{
    if (!(sx_cm == sx_cm) || !(sy_cm == sy_cm) || !(gx_cm == gx_cm) || !(gy_cm == gy_cm)) {
        return false;                        /* NaN input: no plan */
    }

    int sx = clampi((int)((sx_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int sy = clampi((int)((sy_cm - kY0Cm) / kCellCm), 0, kGridNY - 1);
    int gx = clampi((int)((gx_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int gy = clampi((int)((gy_cm - kY0Cm) / kCellCm), 0, kGridNY - 1);

    /* The car stands on the start cell and the finish line is floor by
     * definition: free the 3x3 around both, whatever the ToF marking did. */
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            int i = cellIndex(clampi(sx + dx, 0, kGridNX - 1), clampi(sy + dy, 0, kGridNY - 1));
            occ_[i >> 3] &= (uint8_t)~(1u << (i & 7));
            i = cellIndex(clampi(gx + dx, 0, kGridNX - 1), clampi(gy + dy, 0, kGridNY - 1));
            occ_[i >> 3] &= (uint8_t)~(1u << (i & 7));
        }
    }

    Search &s = scratch_;
    std::memset(s.state, 0, sizeof(s.state));
    std::memset(s.g, 0xFF, sizeof(s.g));
    std::memset(s.heads, 0xFF, sizeof(s.heads));
    std::memset(s.nxt, 0xFF, sizeof(s.nxt));

    const int start = cellIndex(sx, sy);
    const int goal = cellIndex(gx, gy);

    /* Neighbour offsets, fixed order: N, NE, E, SE, S, SW, W, NW. kCost[k]
     * is the cost of the move cur -> neighbour k. */
    static const int kOff[8][2] = {
        { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 },
    };
    static const int kCost[8] = {
        kCostStraight, kCostDiagonal, kCostStraight, kCostDiagonal,
        kCostStraight, kCostDiagonal, kCostStraight, kCostDiagonal,
    };

    s.g[start] = 0u;
    s.state[start] = kOpen;
    const int f0 = octileH(sx, sy, gx, gy);
    s.nxt[start] = s.heads[f0 & kBucketMask];
    s.heads[f0 & kBucketMask] = (uint16_t)start;

    /* Bucket queue discipline: a node is linked exactly once, when first
     * discovered (state fresh -> open). A later better g only overwrites
     * s.g in place - the link is never rewritten, so no chain can be
     * corrupted and every pushed node pops exactly once. A node may pop
     * "late" (after smaller-f work was skipped); that trades a bounded,
     * rare suboptimality for structural safety. */
    bool found = false;
    int budget = kExpandBudget;
    for (int f = f0; f <= kMaxF && !found; f++) {
        uint16_t &head = s.heads[f & kBucketMask];
        while (head != kNil) {
            int cur = head;
            head = s.nxt[cur];              /* consumed: popped for good */
            if (s.state[cur] == kClosed) {
                continue;                    /* defensive: never re-popped */
            }
            s.state[cur] = kClosed;
            if (cur == goal) {
                found = true;
                break;
            }
            if (--budget < 0) {
                return false;                /* pathological map: fail bounded */
            }
            const int cx = cur % kGridNX, cy = cur / kGridNX;
            for (int k = 0; k < 8; k++) {
                const int nx = cx + kOff[k][0], ny = cy + kOff[k][1];
                if (blocked(nx, ny)) {
                    continue;
                }
                const int n = cellIndex(nx, ny);
                if (s.state[n] == kClosed) {
                    continue;                /* popped once: final */
                }
                const uint32_t ng = (uint32_t)s.g[cur] + (uint32_t)kCost[k];
                if (s.state[n] == kOpen) {
                    if (ng < (uint32_t)s.g[n]) {
                        s.g[n] = (uint16_t)ng;   /* improve in place, no relink */
                    }
                    continue;
                }
                s.g[n] = (uint16_t)ng;
                s.state[n] = kOpen;
                const int nf = (int)ng + octileH(nx, ny, gx, gy);
                if (nf > f + kFMaxRise) {
                    return false;            /* defensive: corrupted state */
                }
                uint16_t &bucket = s.heads[nf & kBucketMask];
                s.nxt[n] = bucket;
                bucket = (uint16_t)n;
            }
        }
    }
    if (!found) {
        return false;
    }

    /* Path extraction by walking downhill on g: no parent array needed.
     * cells[0] = goal .. cells[n_cells-1] = start. ponytail: reuse s.nxt[]
     * (bucket links are dead after search) so s.g[] stays intact without UB. */
    uint16_t *cells = s.nxt;
    int n_cells = 0;
    int cur = goal;
    while (cur != start) {
        if (n_cells >= kExtractCap) {
            return false;
        }
        cells[n_cells++] = (uint16_t)cur;
        const int cx = cur % kGridNX, cy = cur / kGridNX;
        int next = -1;
        for (int k = 0; k < 8 && next < 0; k++) {
            const int nx = cx + kOff[k][0], ny = cy + kOff[k][1];
            if (nx < 0 || nx >= kGridNX || ny < 0 || ny >= kGridNY) {
                continue;
            }
            const int n = cellIndex(nx, ny);
            if (s.g[n] == kGUnvisited) {
                continue;
            }
            const int back = k < 4 ? k + 4 : k - 4;   /* move n -> cur */
            if ((int)s.g[cur] - (int)s.g[n] == kCost[back]) {
                next = n;
            }
        }
        if (next < 0) {
            return false;                    /* g corrupted: fail, do not wander */
        }
        cur = next;
    }
    cells[n_cells++] = (uint16_t)start;

    /* Greedy string pulling from the start cell toward the goal: emit the
     * farthest cell the segment stays clear, walk there, repeat. */
    int los_budget = kLosBudget;
    out.n = 0;
    out.x_cm[0] = sx_cm;
    out.y_cm[0] = sy_cm;
    out.n = 1;
    int i = n_cells - 1;                     /* start cell */
    while (i > 0) {
        int j = 0;
        while (j < i - 1 &&
               !lineOfSight(cells[i] % kGridNX, cells[i] / kGridNX,
                            cells[j] % kGridNX, cells[j] / kGridNX, los_budget)) {
            j++;                             /* closer to i: keep looking */
        }
        if (j == 0) {
            break;                           /* start sees the goal cell: no corner */
        }
        if (out.n >= kMaxWaypoints - 1) {
            return false;                    /* polyline cap: fail bounded */
        }
        out.x_cm[out.n] = kX0Cm + kCellCm * (float)(cells[j] % kGridNX);
        out.y_cm[out.n] = kY0Cm + kCellCm * (float)(cells[j] / kGridNX);
        out.n++;
        i = j;
    }
    out.x_cm[out.n] = gx_cm;
    out.y_cm[out.n] = gy_cm;
    out.n++;
    return true;
}

}  // namespace astar
