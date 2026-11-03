/* Host unit test for the taught path recorder (navigation/path_rec.c).
 *
 *   gcc -std=gnu11 -O2 -Wall -Wextra -Werror -Wdouble-promotion -Ifirmware/navigation -Ifirmware/app
 *       firmware/tools/test_path_rec.c firmware/navigation/path_rec.c -lm -o test_path_rec.exe
 */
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

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail != 0;
}
