/* Host test for navigation/path_smooth.c (no hardware, no bsp.h).
 *   gcc -std=c11 -Wall -Wextra -Wdouble-promotion -Werror -O2 \
 *       -Inavigation -Icontrol -Iapp tools/test_path_smooth.c \
 *       navigation/path_smooth.c navigation/golden_path.c control/vel_profile.c \
 *       -lm -o test_path_smooth
 */
#include <math.h>
#include <stdio.h>

#include "golden_path.h"
#include "path_smooth.h"
#include "vel_profile.h"

static int failures;

#define CHECK(cond, msg)                                     \
    do {                                                     \
        if (!(cond)) {                                       \
            printf("FAIL: %s\n", msg);                       \
            failures++;                                      \
        }                                                    \
    } while (0)

/* distance from (px, py) to the segment a-b */
static float dist_seg(float px, float py, float ax, float ay, float bx, float by)
{
    float dx = bx - ax, dy = by - ay;
    float l2 = dx * dx + dy * dy;
    float u = l2 > 1e-9f ? ((px - ax) * dx + (py - ay) * dy) / l2 : 0.0f;

    if (u < 0.0f) {
        u = 0.0f;
    } else if (u > 1.0f) {
        u = 1.0f;
    }
    dx = px - (ax + u * dx);
    dy = py - (ay + u * dy);
    return sqrtf(dx * dx + dy * dy);
}

/* --- route: 30 north, 90L, 30 east, 45L, 40 diagonal, 90R, 40 at -45 deg --- */
static const path_pt_t wp1[] = {
    { 0, 0 }, { 0, 300 }, { 300, 300 }, { 583, 583 }, { 866, 300 },
};

static void test_full_radius(void)
{
    static path_smooth_t sm;
    static const uint8_t ckpt_idx[] = { 1U, 3U };
    int arc_pts = 0;

    if (!path_smooth_build(&sm, wp1, 5U, 20U, 8.0f, ckpt_idx, 2U)) {
        CHECK(false, "build route 1");
        return;
    }
    const path_t *p = &sm.path;
    float len = path_length_cm(p);

    /* spacing: the 1 mm storage grid quantises 45 deg legs (gaps 1.98 to
     * 2.12 cm, exactly like the checked-in golden table) and arc chords run
     * slightly short of the 2 cm arc step; the final gap closes the path. */
    for (uint16_t i = 0; i + 1U < p->n; i++) {
        float dx = 0.1f * (float)(p->pts[i + 1U].x_mm - p->pts[i].x_mm);
        float dy = 0.1f * (float)(p->pts[i + 1U].y_mm - p->pts[i].y_mm);
        float d = sqrtf(dx * dx + dy * dy);

        if (i + 2U == p->n) {
            CHECK(d <= 2.05f, "final gap <= step");
        } else {
            CHECK(fabsf(d - 2.0f) <= 0.15f, "sample spacing 2 cm on the mm grid");
        }
    }

    /* length: the emitter walks 132.82 true cm; (n-1)*step quantises it */
    CHECK(fabsf(len - 132.82f) <= 1.5f, "filleted length 132.82 cm");

    /* arc samples (vmax baked < 255): the integer-mm table makes a single
     * circumcircle read noisy, so assert the MEAN curvature over interior
     * samples and the conservative path_vmax_at envelope instead */
    float ksum = 0.0f;
    int interior = 0;
    for (uint16_t i = 1U; i + 1U < p->n; i++) {
        if (p->vmax_cms[i] >= 255U) {
            continue;
        }
        arc_pts++;
        CHECK(p->vmax_cms[i] >= 50U && p->vmax_cms[i] <= 53U, "baked arc vmax = sqrt(350*8)");
        if (p->vmax_cms[i - 1U] < 255U && p->vmax_cms[i + 1U] < 255U) {
            float k = fabsf(path_curv_at(p, i));

            CHECK(k > 0.02f, "interior arc sample is curved");
            ksum += k;
            interior++;
        }
    }
    CHECK(arc_pts >= 12, "all three arcs sampled");
    CHECK(interior >= 8, "interior arc samples present");
    float kmean = ksum / (float)interior;
    CHECK(fabsf(kmean - 0.125f) <= 0.0125f, "mean arc curvature 1/8 +/- 10%%");
    /* the conservative envelope at the corner apex */
    float v350 = path_vmax_at(p, 28.0f, 350.0f);
    float v100 = path_vmax_at(p, 28.0f, 100.0f);
    CHECK(v350 > 43.0f && v350 <= 52.5f, "apex cap ~52 cm/s at a_lat=350");
    CHECK(v100 > 23.0f && v100 < 32.0f, "apex cap ~28.3 cm/s at a_lat=100");
    /* straights keep the table limit */
    CHECK(path_vmax_at(p, 5.0f, 350.0f) == 255.0f, "straight: unlimited table vmax");

    /* geometry fit: nothing strays more than r*(sqrt2-1) off the polyline */
    for (uint16_t i = 0; i < p->n; i++) {
        float x = 0.1f * (float)p->pts[i].x_mm, y = 0.1f * (float)p->pts[i].y_mm;
        float best = 1e9f;

        for (unsigned j = 0U; j + 1U < 5U; j++) {
            float d = dist_seg(x, y, 0.1f * (float)wp1[j].x_mm, 0.1f * (float)wp1[j].y_mm,
                               0.1f * (float)wp1[j + 1U].x_mm, 0.1f * (float)wp1[j + 1U].y_mm);
            if (d < best) {
                best = d;
            }
        }
        CHECK(best <= 3.4f, "arc stays within r*(sqrt2-1) of the polyline");
    }

    /* G1: heading turns at most step/R between neighbours */
    for (uint16_t i = 0; i + 2U < p->n; i++) {
        float a1 = atan2f((float)(p->pts[i + 1U].y_mm - p->pts[i].y_mm),
                          (float)(p->pts[i + 1U].x_mm - p->pts[i].x_mm));
        float a2 = atan2f((float)(p->pts[i + 2U].y_mm - p->pts[i + 1U].y_mm),
                          (float)(p->pts[i + 2U].x_mm - p->pts[i + 1U].x_mm));
        float da = fabsf(a2 - a1);

        if (da > 3.14159f) {
            da = 6.28318f - da;
        }
        CHECK(da <= 0.40f, "G1 heading step <= 2cm/8cm + mm rounding");
    }

    /* checkpoints: monotonic, corner 1 lands mid-arc around s = 27 cm */
    CHECK(sm.n_ckpt == 2U, "both checkpoints recorded");
    CHECK(sm.ckpt_s_mm[0] >= 240U && sm.ckpt_s_mm[0] <= 320U, "corner-1 ckpt ~270 mm");
    CHECK(sm.ckpt_s_mm[1] > sm.ckpt_s_mm[0], "checkpoints monotonic");

    /* the profile: braking starts ~5 cm before the 22 cm arc (60 -> 46.9
     * needs (60^2-46.9^2)/(2*80) = 8.8 cm), inside the corner the cap owns */
    float s_arc = 0.1f * (float)sm.ckpt_s_mm[0];
    float v = vel_profile_limit(p, s_arc - 8.0f, 60.0f, 80.0f, 350.0f);

    CHECK(v < 54.0f, "profile brakes before the corner (60 -> ~50)");
    v = vel_profile_limit(p, s_arc - 2.0f, 60.0f, 80.0f, 350.0f);
    CHECK(v < 46.0f, "inside the corner: cap ~44.8 at a_lat=350");
    v = vel_profile_limit(p, s_arc - 2.0f, 60.0f, 80.0f, 100.0f);
    CHECK(v < 25.0f, "inside the corner: cap ~23.9 at a_lat=100");

    printf("route 1: %u pts, len %.2f cm, %d arc samples, apex cap %.1f/%.1f cm/s, ckpt %u/%u mm\n",
           (unsigned)p->n, (double)len, arc_pts, (double)v350, (double)v100,
           (unsigned)sm.ckpt_s_mm[0], (unsigned)sm.ckpt_s_mm[1]);
}

/* --- short legs: the radius must shrink, not overlap the neighbours ------- */
static const path_pt_t wp2[] = {
    { 0, 0 }, { 0, 50 }, { 50, 50 },
};

static void test_shrunk_radius(void)
{
    static path_smooth_t sm;

    if (!path_smooth_build(&sm, wp2, 3U, 20U, 8.0f, NULL, 0U)) {
        CHECK(false, "build route 2");
        return;
    }
    int arc_pts = 0, interior = 0;
    float ksum = 0.0f;

    for (uint16_t i = 1U; i + 1U < sm.path.n; i++) {
        float k = fabsf(path_curv_at(&sm.path, i));

        if (k > 0.02f) {
            arc_pts++;
            if (fabsf(path_curv_at(&sm.path, i - 1U)) > 0.02f &&
                fabsf(path_curv_at(&sm.path, i + 1U)) > 0.02f) {
                interior++;
                ksum += k;
            }
        }
    }
    CHECK(arc_pts >= 2, "shrunk arc sampled");
    CHECK(interior >= 2, "shrunk arc interior sampled");
    float k = ksum / (float)interior;
    CHECK(fabsf(k - 0.2f) <= 0.01f, "shrunken radius = 5.0 cm (kappa 0.2)");
    printf("route 2: %u pts, shrunken arc kappa %.3f 1/cm\n", (unsigned)sm.path.n, (double)k);
}

/* --- degenerate inputs rejected, no crash --------------------------------- */
static void test_rejects(void)
{
    static path_smooth_t sm;
    static const path_pt_t one[] = { { 0, 0 } };
    static const path_pt_t dup[] = { { 0, 0 }, { 0, 0 }, { 500, 500 } };

    CHECK(!path_smooth_build(NULL, wp1, 5U, 20U, 8.0f, NULL, 0U), "NULL out rejected");
    CHECK(!path_smooth_build(&sm, one, 1U, 20U, 8.0f, NULL, 0U), "single point rejected");
    CHECK(!path_smooth_build(&sm, dup, 3U, 20U, 8.0f, NULL, 0U), "repeated waypoint rejected");
    CHECK(!path_smooth_build(&sm, wp1, 5U, 0U, 8.0f, NULL, 0U), "zero step rejected");
    CHECK(!path_smooth_build(&sm, wp1, 5U, 20U, 0.1f, NULL, 0U), "tiny radius rejected");
}

/* The sharp corner at the end must not limit the speed at the start: index
 * i - 1 at i = 0 used to wrap to 65535 and read the curvature of the path's end. */
static void test_vmax_at_path_start(void)
{
    static const path_pt_t pts[] = { { 0, 0 }, { 0, 20 }, { 0, 40 }, { 0, 60 }, { 20, 60 }, { 20, 40 } };
    static const uint8_t vmax[] = { 200, 200, 200, 200, 200, 200 };
    const path_t p = { pts, vmax, NULL, 6U, 20U };

    CHECK(path_vmax_at(&p, 0.0f, 100.0f) > 199.0f, "vmax at the start ignores the end of the path");
    CHECK(path_vmax_at(&p, 9.0f, 100.0f) < 50.0f, "vmax still sees the corner when it is near");
}

/* Rule 5: the nose of a restarted car points along the lane. */
static void test_lane_heading(void)
{
    const float deg = 57.29578f;

    CHECK(fabsf(path_lane_heading(20.0f, 30.0f) * deg - 90.0f) < 0.01f, "lane: start leg goes up");
    CHECK(fabsf(path_lane_heading(90.0f, 90.0f) * deg) < 0.01f, "lane: middle goes right");
    CHECK(fabsf(path_lane_heading(150.0f, 30.0f) * deg + 90.0f) < 0.01f, "lane: finish leg goes down");
    CHECK(fabsf(path_lane_heading(30.0f, 90.0f) * deg - 45.0f) < 0.01f, "lane: left corner turns right");
    CHECK(fabsf(path_lane_heading(150.0f, 90.0f) * deg + 45.0f) < 0.01f, "lane: right corner turns down");
}

int main(void)
{
    test_vmax_at_path_start();
    test_lane_heading();
    test_full_radius();
    test_shrunk_radius();
    test_rejects();

    if (failures == 0) {
        printf("test_path_smooth: ALL PASS\n");
        return 0;
    }
    printf("test_path_smooth: %d FAILURE(S)\n", failures);
    return 1;
}
