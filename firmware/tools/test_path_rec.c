/* Host unit test for the taught path recorder (navigation/path_rec.c).
 *
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Ifirmware/navigation -Ifirmware/app -Ifirmware/control
 *       firmware/tools/test_path_rec.c firmware/navigation/path_rec.c firmware/navigation/golden_path.c
 *       firmware/navigation/path_smooth.c firmware/control/params.c
 *       -lm -o test_path_rec.exe
 */
#include <math.h>
#include <stdio.h>

#include "params.h"
#include "path_rec.h"
#include "path_smooth.h"

static int s_fail, s_pass;
#define CHECK(c) do { if (c) { s_pass++; } else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

/* A straight 2 m path with a box on the left between y = 60 and y = 110: the
 * left diagonal reads 12 cm there while it is taught. */
static uint16_t taught_range(float y) { return (y > 60.0f && y < 110.0f) ? 120U : 65535U; }

static void teach_straight(void)
{
    path_rec_start();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;

        path_rec_set_tof(taught_range(y), 65535U, 65535U, 65535U);
        path_rec_feed(0.0f, y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
}

/* Closed loop: the tracker steers the belief back onto the path, so the true
 * offset follows the shift. mm_per_cm is how much range one cm of offset costs:
 * 6.4 for a surface square to the ray, 15.6 for a wall along the path. Returns
 * the true offset left when the car leaves the box. */
static float replay(float offset_cm, float mm_per_cm, float *worst)
{
    const float v = 10.0f, dt = 0.02f, track_gain = 1.5f;   /* one sensor at the 20 ms ToF budget */
    float truth = offset_cm, belief = 0.0f;

    *worst = fabsf(offset_cm);
    for (float s = 0.0f; s < 110.0f; s += v * dt) {
        uint16_t r = taught_range(s);

        if (r < 1000U) {
            r = (uint16_t)lroundf((float)r - truth * mm_per_cm);
        }
        float fix = path_rec_tof_fix(0U, s, r);
        /* Odometry saw nothing, so the shift moves the belief by itself. */
        belief += fix;
        float steer = -track_gain * belief * dt;
        truth += steer;
        belief += steer;
        if (s > 60.0f && fabsf(truth) > *worst) {
            *worst = fabsf(truth);
        }
    }
    return truth;
}

static void test_tof_fix(void)
{
    float worst;

    teach_straight();

    /* Same reading as when taught: nothing to fix. */
    CHECK(path_rec_tof_fix(0U, 80.0f, 120U) == 0.0f);
    /* Short on the left: the car is left, so the belief moves left. */
    CHECK(path_rec_tof_fix(0U, 80.0f, 100U) > 0.0f);
    CHECK(path_rec_tof_fix(0U, 80.0f, 140U) < 0.0f);
    /* Nothing was taught here, or the reading is too far off to be an offset. */
    CHECK(path_rec_tof_fix(0U, 20.0f, 100U) == 0.0f);
    CHECK(path_rec_tof_fix(1U, 80.0f, 100U) == 0.0f);
    CHECK(path_rec_tof_fix(0U, 80.0f, 40U) == 0.0f);
    CHECK(path_rec_tof_fix(0U, 80.0f, 65535U) == 0.0f);
    /* The box edge: a small error along the path would look like a big offset. */
    CHECK(path_rec_tof_fix(0U, 60.0f, 100U) == 0.0f);
    CHECK(path_rec_tof_fix(0U, 110.0f, 100U) == 0.0f);

    /* Further from the object than when taught, past the taught window: still corrected. */
    path_rec_start();
    for (int i = 0; i <= 2000; i++) {
        path_rec_set_tof(270U, 65535U, 65535U, 65535U);
        path_rec_feed(0.0f, 0.1f * (float)i);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
    CHECK(path_rec_tof_fix(0U, 80.0f, 330U) < 0.0f);     /* reads long on the left: the car is right of the path */
    CHECK(path_rec_tof_fix(0U, 80.0f, 400U) == 0.0f);    /* too far off to be an offset */
    /* Nothing near when taught stays unusable, whatever is read now. */
    path_rec_start();
    for (int i = 0; i <= 2000; i++) {
        path_rec_set_tof(600U, 65535U, 65535U, 65535U);
        path_rec_feed(0.0f, 0.1f * (float)i);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
    CHECK(path_rec_tof_fix(0U, 80.0f, 450U) == 0.0f);

    teach_straight();
    /* A 3 cm start error shrinks while the car passes the box, either way, and
     * the loop does not ring on the steeper wall geometry. */
    for (float k = 6.4f; k < 20.0f; k += 9.2f) {
        float end = replay(3.0f, k, &worst);
        CHECK(fabsf(end) < 1.0f);
        CHECK(worst <= 3.0f);
        end = replay(-3.0f, k, &worst);
        CHECK(fabsf(end) < 1.0f);
        CHECK(worst <= 3.0f);
    }
}

/* Straight 2 m with a face straight ahead at y = 150 cm: both fronts read
 * (150 - y) cm on the approach. At the start the left diagonal reads 120 mm,
 * the right 200, the fronts 300 (something stands ahead of the start). */
static uint16_t front_range(float y)
{
    if (y < 4.0f) {
        return 300U;
    }
    float d = (150.0f - y) * 10.0f;
    return (d >= 30.0f && d <= 500.0f) ? (uint16_t)lroundf(d) : 65535U;
}

static void teach_face(void)
{
    path_rec_start();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;
        uint16_t f = front_range(y);

        path_rec_set_tof(y < 4.0f ? 120U : 65535U, y < 4.0f ? 200U : 65535U, f, f);
        path_rec_feed(0.0f, y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
}

static void test_front_fix(void)
{
    teach_face();
    /* As taught: nothing to do. Short: the car is further along. Long: behind. */
    CHECK(path_rec_front_fix(PATH_REC_TOF_FRONT_L, 120.0f, 300U) == 0.0f);
    CHECK(path_rec_front_fix(PATH_REC_TOF_FRONT_L, 120.0f, 280U) > 0.0f);
    CHECK(path_rec_front_fix(PATH_REC_TOF_FRONT_R, 120.0f, 320U) < 0.0f);
    /* Diagonals, far off readings, and stretches with no face ahead are not used. */
    CHECK(path_rec_front_fix(0U, 120.0f, 280U) == 0.0f);
    CHECK(path_rec_front_fix(PATH_REC_TOF_FRONT_L, 120.0f, 400U) == 0.0f);
    CHECK(path_rec_front_fix(PATH_REC_TOF_FRONT_L, 60.0f, 280U) == 0.0f);
    /* A diagonal box beside the path (teach_straight) never looks like a face. */
    teach_straight();
    CHECK(path_rec_front_fix(PATH_REC_TOF_FRONT_L, 80.0f, 100U) == 0.0f);

    /* Closed loop: odometry 3 cm short or long of the truth, the face pulls it in. */
    teach_face();
    for (float e0 = -3.0f; e0 <= 3.0f; e0 += 6.0f) {
        float belief = 60.0f, truth = 60.0f + e0;
        const float step = 10.0f * 0.02f;           /* 10 cm/s, one front sample per 20 ms */

        while (belief < 140.0f) {
            belief += step;
            truth += step;
            float d = (150.0f - truth) * 10.0f;
            uint16_t r = (d >= 30.0f && d <= 500.0f) ? (uint16_t)lroundf(d) : 65535U;

            belief += path_rec_front_fix(PATH_REC_TOF_FRONT_L, belief, r);
        }
        printf("front fix: start error %.0f cm -> %.2f cm at the face\n", (double)e0, (double)(truth - belief));
        CHECK(fabsf(truth - belief) < 0.5f);
    }
}

static void test_start_offset(void)
{
    float lat, fwd;

    path_rec_clear();
    {
        const uint16_t live[4] = { 120U, 200U, 300U, 300U };
        CHECK(path_rec_start_offset(live, &lat, &fwd) == 0U);
    }
    teach_face();
    {
        const uint16_t live[4] = { 120U, 200U, 300U, 300U };    /* placed as taught */
        CHECK(path_rec_start_offset(live, &lat, &fwd) == (PATH_REC_START_LAT | PATH_REC_START_FWD));
        CHECK(fabsf(lat) < 0.05f && fabsf(fwd) < 0.05f);
    }
    {
        /* Left and 2 cm forward. Lateral uses the smallest offset that fits (x sin 40),
         * as path_rec_tof_fix does: 20 mm of range is 1.28 cm, the run fix does the rest. */
        const uint16_t live[4] = { 100U, 220U, 280U, 280U };
        CHECK(path_rec_start_offset(live, &lat, &fwd) == (PATH_REC_START_LAT | PATH_REC_START_FWD));
        CHECK(fabsf(lat - 1.28f) < 0.05f && fabsf(fwd - 2.0f) < 0.1f);
    }
    {
        const uint16_t live[4] = { 133U, 65535U, 65535U, 320U }; /* right by 0.8 cm, back 2 cm, one sensor each */
        CHECK(path_rec_start_offset(live, &lat, &fwd) == (PATH_REC_START_LAT | PATH_REC_START_FWD));
        CHECK(lat < -0.7f && lat > -0.95f && fabsf(fwd + 2.0f) < 0.1f);
    }
    {
        const uint16_t live[4] = { 100U, 160U, 450U, 65535U };  /* diagonals disagree, front too far off */
        CHECK(path_rec_start_offset(live, &lat, &fwd) == 0U);
    }
}

static void test_params_image(void)
{
    static float v[32];
    uint32_t n = params_count();
    float got = 0.0f;

    CHECK(n <= 32U);                                  /* cmd_save has room for the whole table */
    params_reset();
    CHECK(params_set("FENCE", 22.0f));
    params_export(v);
    uint32_t crc = params_crc(v, n);
    params_reset();
    CHECK(params_get("FENCE", &got) && got == 15.0f);
    CHECK(params_import(v, n, crc) && params_get("FENCE", &got) && got == 22.0f);

    /* A damaged image, another firmware's table or a wild value leave the defaults. */
    params_reset();
    CHECK(!params_import(v, n, crc + 1U));
    CHECK(!params_import(v, n - 1U, params_crc(v, n - 1U)));
    v[0] = 1e9f;
    CHECK(!params_import(v, n, params_crc(v, n)));
    CHECK(params_get("FENCE", &got) && got == 15.0f);

    /* The side offset really comes from the table. */
    CHECK(params_set("DET_SIDE", 20.0f));
    params_reset();
}

/* Taught along x = 0, with something 15 cm to the left and 15 cm to the right
 * around y = 50, as beside a bottle and a box. */
static void test_detour(void)
{
    static path_smooth_t out;
    path_pt_t line[PATH_REC_DETOUR_WP];
    float rejoin;

    path_rec_start();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;
        uint16_t near = (y > 40.0f && y < 60.0f) ? 150U : 65535U;

        path_rec_set_tof(near, near, 65535U, 65535U);
        path_rec_feed(0.0f, y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);

    /* As taught, with room on the left only or the right only. */
    CHECK(path_rec_detour_side(50.0f, 160U, 140U) == 1);
    CHECK(path_rec_detour_side(50.0f, 140U, 160U) == -1);
    /* Replay 2: lost the left object, sees nothing on the right. It reads further
     * from the left than taught, so it is right of the path: back to the left,
     * though the right looks just as open. */
    CHECK(path_rec_detour_side(50.0f, 550U, 150U) == 1);
    CHECK(path_rec_detour_side(50.0f, 150U, 550U) == -1);
    /* Nothing was taught here: a new cube, take the side with more room. */
    CHECK(path_rec_detour_side(120.0f, 500U, 200U) == 1);
    CHECK(path_rec_detour_side(120.0f, 200U, 500U) == -1);
    /* The side it has to take is too tight. */
    CHECK(path_rec_detour_side(120.0f, 100U, 90U) == 0);
    CHECK(path_rec_detour_side(50.0f, 100U, 90U) == 0);

    /* Around a cube on the path: stays clear of it, ends on the taught path. */
    for (int side = -1; side <= 1; side += 2) {
        const float hx = 0.0f, hy = 100.0f;      /* near face of a cube 5 cm either side, 10 deep */

        CHECK(path_rec_detour_line(0.0f, 88.0f, 1.5707963f, hx, hy, side, line, &rejoin));
        CHECK(path_smooth_build(&out, line, PATH_REC_DETOUR_WP, 20U, 8.0f, NULL, 0));
        float clear = 1e9f;
        for (uint16_t i = 0U; i < out.path.n; i++) {
            float x = 0.1f * (float)out.path.pts[i].x_mm, y = 0.1f * (float)out.path.pts[i].y_mm;
            float dx = fabsf(x) - 5.0f, dy = y < 100.0f ? 100.0f - y : (y > 110.0f ? y - 110.0f : 0.0f);
            float d = hypotf(dx > 0.0f ? dx : 0.0f, dy);

            CHECK(-(float)side * x > -0.5f);   /* heading +Y, so left is -X: never swings to the other side */
            if (d < clear) {
                clear = d;
            }
        }
        printf("detour side %d: clearance to the cube %.1f cm, %u points, rejoin %.0f cm\n", side, (double)clear, (unsigned)out.path.n, (double)rejoin);
        CHECK(clear >= 5.0f);                    /* half the car 4.1 + a margin */
        const path_pt_t *end = &out.path.pts[out.path.n - 1U];
        float ex, ey;
        path_point_at(path_rec_path(), rejoin, &ex, &ey);
        CHECK(hypotf(0.1f * (float)end->x_mm - ex, 0.1f * (float)end->y_mm - ey) < 2.5f);
        CHECK(rejoin > 110.0f);
    }
    /* On a bend with the car pointing 40 deg off the path, as in the first detour
     * on the car: it must not rejoin 70 cm further on. */
    path_rec_start();
    for (int i = 0; i <= 3000; i++) {
        float y = 0.1f * (float)i;

        path_rec_feed(15.0f * sinf(y * 0.05f), y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
    float s_at = path_project(path_rec_path(), 8.0f, 60.0f, 0.0f, path_length_cm(path_rec_path()), NULL);
    CHECK(path_rec_detour_line(4.0f, 50.0f, 1.5707963f + 0.7f, 8.0f, 60.0f, 1, line, &rejoin));
    CHECK(rejoin - s_at >= 20.0f && rejoin - s_at <= 35.0f);
    teach_straight();
    /* The fence: a car swung well off the path may not detour further out. */
    CHECK(!path_rec_detour_line(0.0f, 88.0f, 1.5707963f, 8.0f, 100.0f, -1, line, &rejoin));
    /* Heading +Y: side -1 is right, +X. From a hit 8 cm right, right goes to x = 20. */
    CHECK(path_rec_detour_line(0.0f, 88.0f, 1.5707963f, 8.0f, 100.0f, 1, line, &rejoin));

    /* Something new ahead, or what the taught run saw at this spot too. */
    path_rec_start();
    for (int i = 0; i <= 2000; i++) {
        float y = 0.1f * (float)i;

        path_rec_set_tof(65535U, 65535U, (y > 50.0f && y < 70.0f) ? 200U : 65535U, 65535U);
        path_rec_feed(0.0f, y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);
    CHECK(!path_rec_front_unexpected(PATH_REC_TOF_FRONT_L, 60.0f, 220U));
    CHECK(path_rec_front_unexpected(PATH_REC_TOF_FRONT_R, 60.0f, 220U));
    CHECK(path_rec_front_unexpected(PATH_REC_TOF_FRONT_L, 60.0f, 120U));   /* much nearer than taught */
    CHECK(path_rec_front_unexpected(PATH_REC_TOF_FRONT_L, 120.0f, 220U));  /* nothing taught here */
    CHECK(!path_rec_front_unexpected(0U, 60.0f, 220U));                    /* not a front sensor */
    teach_straight();

    /* Too near the end of the path to come back. */
    CHECK(!path_rec_detour_line(0.0f, 180.0f, 1.5707963f, 0.0f, 192.0f, 1, line, &rejoin));
    CHECK(!path_rec_detour_line(0.0f, 88.0f, 1.5707963f, 0.0f, 100.0f, 0, line, &rejoin));
}

int main(void)
{
    /* Nothing is kept before the start. */
    path_rec_feed(1.0f, 1.0f);
    CHECK(path_rec_count() == 0U && !path_rec_active());

    /* The first point is always kept, millimetres, signs intact. */
    path_rec_start();
    path_rec_feed(-1.25f, 3.5f);
    CHECK(path_rec_active() && path_rec_count() == 1U);
    CHECK(path_rec_points()[0].x_mm == -13 && path_rec_points()[0].y_mm == 35);

    /* A car standing still or turning in place adds nothing. */
    for (int i = 0; i < 1000; i++) {
        path_rec_feed(-1.25f + 0.001f * (float)(i % 3), 3.5f);
    }
    CHECK(path_rec_count() == 1U);

    /* One point per 2 cm of travel. */
    for (int i = 1; i <= 2000; i++) {
        path_rec_feed(-1.25f, 3.5f + 0.01f * (float)i);
    }
    CHECK(path_rec_count() == 11U);
    CHECK(path_rec_points()[10].y_mm == 235);

    /* Stop freezes the table, and it can still be read. */
    path_rec_stop();
    path_rec_feed(50.0f, 50.0f);
    CHECK(path_rec_count() == 11U && !path_rec_active());

    /* A full table stops growing instead of overrunning. */
    path_rec_start();
    CHECK(path_rec_count() == 0U);
    for (int i = 0; i < 2 * (int)PATH_REC_MAX; i++) {
        path_rec_feed(0.0f, 3.0f * (float)i);
    }
    CHECK(path_rec_count() == PATH_REC_MAX);

    /* ---- build ---- */
    path_rec_clear();
    CHECK(path_rec_path() == NULL);

    path_rec_start();
    path_rec_feed(0.0f, 0.0f);
    path_rec_feed(0.0f, 3.0f);
    path_rec_stop();
    CHECK(path_rec_build() != NULL && path_rec_path() == NULL);   /* too short */

    /* A U with +-3 mm of hand jitter: up 100 cm, a 30 cm radius half circle, down 100 cm. */
    path_rec_start();
    for (int i = 0; i <= 2942; i++) {
        float s = 0.1f * (float)i, x, y;
        float j = 0.3f * sinf(s * 1.7f);

        if (s <= 100.0f) {
            x = j;
            y = s;
        } else if (s <= 100.0f + 94.25f) {
            float a = (s - 100.0f) / 30.0f;

            x = 30.0f - 30.0f * cosf(a);
            y = 100.0f + 30.0f * sinf(a);
        } else {
            x = 60.0f + j;
            y = 100.0f - (s - 194.25f);
        }
        path_rec_feed(x, y);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);

    const path_t *p = path_rec_path();
    CHECK(p != NULL && p->step_mm == 20U && p->n > 100U && p->n <= path_rec_count());
    CHECK(p->pts[0].x_mm == path_rec_points()[0].x_mm && p->pts[0].y_mm == path_rec_points()[0].y_mm);
    int bad_step = 0;
    float kmax = 0.0f;
    for (uint16_t i = 1U; p != NULL && i < p->n; i++) {
        float d = hypotf((float)(p->pts[i].x_mm - p->pts[i - 1U].x_mm),
                         (float)(p->pts[i].y_mm - p->pts[i - 1U].y_mm));
        /* the tracker takes arc = index * step, a corner chord reads a bit short */
        if (fabsf(d - 20.0f) > 1.5f) {
            bad_step++;
        }
        float k = fabsf(path_curv_at(p, i));
        if (k > kmax) {
            kmax = k;
        }
    }
    CHECK(bad_step == 0);
    CHECK(kmax < 0.2f);                       /* jitter gone: no radius under 5 cm */
    CHECK(fabsf(path_length_cm(p) - 294.0f) < 8.0f);
    CHECK(p->vmax_cms[0] > 0U && p->ckpt_s_mm[0] == 0U);

    /* The flash image round-trips, a damaged one is refused. */
    uint16_t n = p->n;
    static path_rec_image_t copy;
    copy = *path_rec_image();
    uint32_t crc = path_rec_crc(&copy);
    path_rec_clear();
    CHECK(path_rec_load(&copy, n, crc) && path_rec_path() != NULL && path_rec_path()->n == n);
    copy.pts[7].x_mm++;
    path_rec_clear();
    CHECK(!path_rec_load(&copy, n, crc) && path_rec_path() == NULL);
    copy.pts[7].x_mm--;
    copy.tof[1][7]++;
    CHECK(!path_rec_load(&copy, n, crc));
    copy.tof[1][7]--;
    CHECK(path_rec_load(&copy, n, crc));

    /* Backing up is refused, and the good path survives the refusal. */
    path_rec_start();
    for (int i = 0; i <= 500; i++) {
        path_rec_feed(0.0f, 0.1f * (float)i);
    }
    for (int i = 500; i >= 300; i--) {
        path_rec_feed(0.0f, 0.1f * (float)i);
    }
    path_rec_stop();
    CHECK(path_rec_build() != NULL);
    CHECK(path_rec_path() != NULL && path_rec_path()->n == n);

    /* A pivot on the spot does not count as backing up. */
    path_rec_start();
    for (int i = 0; i <= 500; i++) {
        path_rec_feed(0.0f, 0.1f * (float)i);
    }
    for (int i = 0; i <= 500; i++) {
        path_rec_feed(0.1f * (float)i, 50.0f);
    }
    path_rec_stop();
    CHECK(path_rec_build() == NULL);

    test_params_image();
    test_tof_fix();
    test_front_fix();
    test_start_offset();
    test_detour();

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
