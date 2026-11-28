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
constexpr uint8_t  kStateMask  = 0x03u;
constexpr uint8_t  kOpen       = 1u;
constexpr uint8_t  kClosed     = 2u;

constexpr int kCostStraight = 10;    /* 2 cm, in fixed "deci-cell" units */
constexpr int kCostDiagonal = 14;
constexpr int kBucketCount  = 64;    /* Dial window, power of two */
constexpr int kBucketMask   = kBucketCount - 1;
/* Max f rise from one expansion: octile increase <= 2 x 14 plus soft clearance
 * penalty <= 12 stays well below the 64-bucket Dial window. */
constexpr int kMaxPenalty   = 12;
constexpr int kFMaxRise     = 2 * kCostDiagonal + kMaxPenalty;
constexpr int kMaxF         = 4 * kCostDiagonal * (kGridNX + kGridNY);
constexpr int kExpandBudget = 20000;   /* expansions per plan, ~3x node count */
constexpr int kLosBudget    = 60000;   /* cell samples per plan */
constexpr int kExtractCap   = 2 * (kGridNX + kGridNY);
constexpr float kLosStepCm  = 0.5f;    /* min step rule: >= 0.1 cm */
constexpr int kPruneMinClr  = 4;       /* shortcuts keep >= 4 cm extra clearance past occ_ (nose-safe) */

int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* Soft wall-hugging penalty from Chamfer clearance packed in state[i] >> 2.
 * Non-negative and cell-local so Dial monotonicity and g-backtrack stay exact. */
inline int cellPenalty(uint8_t st)
{
    int c = (int)(st >> 2);
    if (c <= 2) {
        return 12;
    }
    if (c <= 4) {
        return 5;
    }
    if (c <= 6) {
        return 2;
    }
    return 0;
}

/* Octile heuristic from (ix, iy) to horizontal segment [gx0, gx1] at gy. */
int bandOctileH(int ix, int iy, int gx0, int gx1, int gy)
{
    int dx = ix < gx0 ? gx0 - ix : (ix > gx1 ? ix - gx1 : 0);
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

/* 2-pass Chamfer 2-3 clearance transform (cm, 0..63) packed into state[i] >> 2
 * while clearing the lower 2 A* state bits to 0 (fresh). Zero extra RAM. */
void Planner::buildClearanceField(void)
{
    Search &s = scratch_;
    for (int iy = 0; iy < kGridNY; iy++) {
        for (int ix = 0; ix < kGridNX; ix++) {
            int i = cellIndex(ix, iy);
            int v = blocked(ix, iy) ? 0 : 63;
            if (v > 0) {
                if (ix > 0) {
                    int c = (int)(s.state[i - 1] >> 2) + 2;
                    if (c < v) v = c;
                }
                if (iy > 0) {
                    int c = (int)(s.state[i - kGridNX] >> 2) + 2;
                    if (c < v) v = c;
                    if (ix > 0) {
                        int d = (int)(s.state[i - kGridNX - 1] >> 2) + 3;
                        if (d < v) v = d;
                    }
                    if (ix + 1 < kGridNX) {
                        int d = (int)(s.state[i - kGridNX + 1] >> 2) + 3;
                        if (d < v) v = d;
                    }
                }
            }
            s.state[i] = (uint8_t)(v << 2);
        }
    }
    for (int iy = kGridNY - 1; iy >= 0; iy--) {
        for (int ix = kGridNX - 1; ix >= 0; ix--) {
            int i = cellIndex(ix, iy);
            int v = (int)(s.state[i] >> 2);
            if (v > 0) {
                if (ix + 1 < kGridNX) {
                    int c = (int)(s.state[i + 1] >> 2) + 2;
                    if (c < v) v = c;
                }
                if (iy + 1 < kGridNY) {
                    int c = (int)(s.state[i + kGridNX] >> 2) + 2;
                    if (c < v) v = c;
                    if (ix + 1 < kGridNX) {
                        int d = (int)(s.state[i + kGridNX + 1] >> 2) + 3;
                        if (d < v) v = d;
                    }
                    if (ix > 0) {
                        int d = (int)(s.state[i + kGridNX - 1] >> 2) + 3;
                        if (d < v) v = d;
                    }
                }
                s.state[i] = (uint8_t)(v << 2);
            }
        }
    }
}

bool Planner::findNearestFree(int ix, int iy, int max_r, int &ox, int &oy) const
{
    if (!blocked(ix, iy)) {
        ox = ix;
        oy = iy;
        return true;
    }
    int best_d2 = 1000000;
    int best_clr = -1;
    bool found = false;
    for (int dy = -max_r; dy <= max_r; dy++) {
        for (int dx = -max_r; dx <= max_r; dx++) {
            int nx = ix + dx, ny = iy + dy;
            if (blocked(nx, ny)) {
                continue;
            }
            int d2 = dx * dx + dy * dy;
            int clr = (int)(scratch_.state[cellIndex(nx, ny)] >> 2);
            if (d2 < best_d2 || (d2 == best_d2 && clr > best_clr)) {
                best_d2 = d2;
                best_clr = clr;
                ox = nx;
                oy = ny;
                found = true;
            }
        }
    }
    return found;
}

/* March the segment at kLosStepCm and reject if any sample falls in a blocked
 * cell or below min_clr (extra buffer so corner fillets stay clear of cubes). */
bool Planner::lineOfSight(int ax, int ay, int bx, int by, int min_clr, int &budget) const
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
        if (min_clr > 0 && k > 0 && k < n) {
            int clr = (int)(scratch_.state[cellIndex(ix, iy)] >> 2);
            if (clr < min_clr) {
                return false;
            }
        }
        x += step_x;
        y += step_y;
    }
    return true;
}

bool Planner::planImpl(int sx, int sy, int gx0, int gx1, int gy,
                       float sx_cm, float sy_cm, float gx_cm, float gy_cm,
                       bool exact_goal, Waypoints &out)
{
    Search &s = scratch_;
    std::memset(s.g, 0xFF, sizeof(s.g));
    std::memset(s.heads, 0xFF, sizeof(s.heads));
    std::memset(s.nxt, 0xFF, sizeof(s.nxt));

    const int start = cellIndex(sx, sy);

    static const int kOff[8][2] = {
        { 0, 1 }, { 1, 1 }, { 1, 0 }, { 1, -1 }, { 0, -1 }, { -1, -1 }, { -1, 0 }, { -1, 1 },
    };
    static const int kCost[8] = {
        kCostStraight, kCostDiagonal, kCostStraight, kCostDiagonal,
        kCostStraight, kCostDiagonal, kCostStraight, kCostDiagonal,
    };

    s.g[start] = 0u;
    s.state[start] = (uint8_t)((s.state[start] & (uint8_t)~kStateMask) | kOpen);
    const int f0 = bandOctileH(sx, sy, gx0, gx1, gy);
    s.nxt[start] = s.heads[f0 & kBucketMask];
    s.heads[f0 & kBucketMask] = (uint16_t)start;

    int goal = -1;
    int budget = kExpandBudget;
    for (int f = f0; f <= kMaxF && goal < 0; f++) {
        uint16_t &head = s.heads[f & kBucketMask];
        while (head != kNil) {
            int cur = head;
            head = s.nxt[cur];              /* consumed: popped for good */
            if ((s.state[cur] & kStateMask) == kClosed) {
                continue;                    /* defensive: never re-popped */
            }
            s.state[cur] = (uint8_t)((s.state[cur] & (uint8_t)~kStateMask) | kClosed);
            const int cx = cur % kGridNX, cy = cur / kGridNX;
            if (cy == gy && cx >= gx0 && cx <= gx1) {
                goal = cur;
                break;
            }
            if (--budget < 0) {
                return false;                /* pathological map: fail bounded */
            }
            for (int k = 0; k < 8; k++) {
                const int nx = cx + kOff[k][0], ny = cy + kOff[k][1];
                if (blocked(nx, ny)) {
                    continue;
                }
                const int n = cellIndex(nx, ny);
                const uint8_t nst = s.state[n];
                if ((nst & kStateMask) == kClosed) {
                    continue;                /* popped once: final */
                }
                const uint32_t ng = (uint32_t)s.g[cur] + (uint32_t)kCost[k] + (uint32_t)cellPenalty(nst);
                if (ng >= kGUnvisited) {
                    continue;
                }
                if ((nst & kStateMask) == kOpen) {
                    if (ng < (uint32_t)s.g[n]) {
                        const int hn = bandOctileH(nx, ny, gx0, gx1, gy);
                        const int old_f = (int)s.g[n] + hn;
                        const int nf = (int)ng + hn;
                        if (nf < f || nf > f + kFMaxRise) {
                            return false;
                        }
                        uint16_t *pp = &s.heads[old_f & kBucketMask];
                        int hops = kCells;
                        while (*pp != kNil && *pp != (uint16_t)n && --hops >= 0) {
                            pp = &s.nxt[*pp];
                        }
                        if (*pp == (uint16_t)n) {
                            *pp = s.nxt[n];
                        }
                        s.g[n] = (uint16_t)ng;
                        uint16_t &bucket = s.heads[nf & kBucketMask];
                        s.nxt[n] = bucket;
                        bucket = (uint16_t)n;
                    }
                    continue;
                }
                s.g[n] = (uint16_t)ng;
                s.state[n] = (uint8_t)((nst & (uint8_t)~kStateMask) | kOpen);
                const int nf = (int)ng + bandOctileH(nx, ny, gx0, gx1, gy);
                if (nf > f + kFMaxRise) {
                    return false;            /* defensive: corrupted state */
                }
                uint16_t &bucket = s.heads[nf & kBucketMask];
                s.nxt[n] = bucket;
                bucket = (uint16_t)n;
            }
        }
    }
    if (goal < 0) {
        return false;
    }

    /* Path extraction by walking downhill on g: cells[0] = goal .. cells[n_cells-1] = start.
     * ponytail: reuse s.nxt[] (bucket links dead after search) so s.g[] and s.state[] stay intact. */
    uint16_t *cells = s.nxt;
    int n_cells = 0;
    int cur = goal;
    while (cur != start) {
        if (n_cells >= kExtractCap) {
            return false;
        }
        cells[n_cells++] = (uint16_t)cur;
        const int cx = cur % kGridNX, cy = cur / kGridNX;
        const int pen = cellPenalty(s.state[cur]);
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
            const int back = k < 4 ? k + 4 : k - 4;
            if ((int)s.g[cur] - (int)s.g[n] == kCost[back] + pen) {
                next = n;
            }
        }
        if (next < 0) {
            return false;
        }
        cur = next;
    }
    cells[n_cells++] = (uint16_t)start;

    /* Greedy string pulling from start toward goal, preferring shortcuts with
     * >= kPruneMinClr cm extra clearance so fillet arcs never clip cube corners. */
    int los_budget = kLosBudget;
    out.n = 0;
    out.x_cm[0] = sx_cm;
    out.y_cm[0] = sy_cm;
    out.n = 1;
    int i = n_cells - 1;
    /* If start was snapped away from an inflated rim, emit the snapped cell first. */
    float snap_x = kX0Cm + kCellCm * (float)sx;
    float snap_y = kY0Cm + kCellCm * (float)sy;
    if (hypotf(snap_x - sx_cm, snap_y - sy_cm) > kCellCm && n_cells > 1) {
        out.x_cm[out.n] = snap_x;
        out.y_cm[out.n] = snap_y;
        out.n++;
    }
    while (i > 0) {
        int j = 0;
        while (j < i - 1 &&
               !lineOfSight(cells[i] % kGridNX, cells[i] / kGridNX,
                            cells[j] % kGridNX, cells[j] / kGridNX, kPruneMinClr, los_budget)) {
            j++;
        }
        if (j == 0) {
            break;
        }
        if (out.n >= kMaxWaypoints - 1) {
            return false;
        }
        out.x_cm[out.n] = kX0Cm + kCellCm * (float)(cells[j] % kGridNX);
        out.y_cm[out.n] = kY0Cm + kCellCm * (float)(cells[j] / kGridNX);
        out.n++;
        i = j;
    }
    out.x_cm[out.n] = exact_goal ? gx_cm : (kX0Cm + kCellCm * (float)(goal % kGridNX));
    out.y_cm[out.n] = gy_cm;
    out.n++;
    return true;
}

bool Planner::plan(float sx_cm, float sy_cm, float gx_cm, float gy_cm, Waypoints &out)
{
    if (!(sx_cm == sx_cm) || !(sy_cm == sy_cm) || !(gx_cm == gx_cm) || !(gy_cm == gy_cm)) {
        return false;                        /* NaN input: no plan */
    }
    if (gx_cm < 0.0f || gx_cm > kArenaWCm || gy_cm < 0.0f || gy_cm > kArenaHCm) {
        return false;                        /* goal outside arena: never reachable */
    }

    buildClearanceField();

    int sx = clampi((int)((sx_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int sy = clampi((int)((sy_cm - kY0Cm) / kCellCm), 0, kGridNY - 1);
    int gx = clampi((int)((gx_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int gy = clampi((int)((gy_cm - kY0Cm) / kCellCm), 0, kGridNY - 1);

    int sx2, sy2, gx2, gy2;
    if (!findNearestFree(sx, sy, 5, sx2, sy2) || !findNearestFree(gx, gy, 1, gx2, gy2)) {
        return false;
    }
    return planImpl(sx2, sy2, gx2, gx2, gy2, sx_cm, sy_cm, gx_cm, gy_cm, true, out);
}

bool Planner::planToBand(float sx_cm, float sy_cm, float gx_min_cm, float gx_max_cm,
                         float gy_cm, Waypoints &out)
{
    if (!(sx_cm == sx_cm) || !(sy_cm == sy_cm) || !(gx_min_cm == gx_min_cm) ||
        !(gx_max_cm == gx_max_cm) || !(gy_cm == gy_cm) || gx_min_cm > gx_max_cm) {
        return false;
    }

    buildClearanceField();

    int sx = clampi((int)((sx_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int sy = clampi((int)((sy_cm - kY0Cm) / kCellCm), 0, kGridNY - 1);
    int gx0 = clampi((int)ceilf((gx_min_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int gx1 = clampi((int)floorf((gx_max_cm - kX0Cm) / kCellCm), 0, kGridNX - 1);
    int gy = clampi((int)((gy_cm - kY0Cm) / kCellCm), 0, kGridNY - 1);
    if (gx0 > gx1) {
        return false;
    }

    int sx2, sy2;
    if (!findNearestFree(sx, sy, 5, sx2, sy2)) {
        return false;
    }
    return planImpl(sx2, sy2, gx0, gx1, gy, sx_cm, sy_cm, 0.5f * (gx_min_cm + gx_max_cm), gy_cm, false, out);
}

}  // namespace astar
