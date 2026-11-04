/* Host unit test for the taught path recorder (navigation/path_rec.c).
 *
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Ifirmware/navigation -Ifirmware/app
 *       firmware/tools/test_path_rec.c firmware/navigation/path_rec.c firmware/navigation/golden_path.c
 *       -lm -o test_path_rec.exe
 */
#include <math.h>
#include <stdio.h>

#include "path_rec.h"

static int s_fail, s_pass;
#define CHECK(c) do { if (c) { s_pass++; } else { s_fail++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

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
    uint32_t crc = path_rec_crc(p->pts, n);
    static path_pt_t copy[PATH_REC_MAX];
    for (uint16_t i = 0U; i < n; i++) {
        copy[i] = p->pts[i];
    }
    path_rec_clear();
    CHECK(path_rec_load(copy, n, crc) && path_rec_path() != NULL && path_rec_path()->n == n);
    copy[7].x_mm++;
    path_rec_clear();
    CHECK(!path_rec_load(copy, n, crc) && path_rec_path() == NULL);
    copy[7].x_mm--;
    CHECK(path_rec_load(copy, n, crc));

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

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
