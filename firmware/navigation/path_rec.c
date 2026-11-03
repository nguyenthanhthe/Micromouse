#include "path_rec.h"

#include <math.h>

static path_pt_t s_pts[PATH_REC_MAX];
static uint16_t s_n;
static bool s_on;
static float s_last_x, s_last_y;

void path_rec_start(void)
{
    s_n = 0U;
    s_on = true;
}

void path_rec_stop(void) { s_on = false; }
bool path_rec_active(void) { return s_on; }
uint16_t path_rec_count(void) { return s_n; }
const path_pt_t *path_rec_points(void) { return s_pts; }

void path_rec_feed(float x_cm, float y_cm)
{
    if (!s_on || s_n >= PATH_REC_MAX) {
        return;
    }
    if (s_n > 0U) {
        float dx = x_cm - s_last_x, dy = y_cm - s_last_y;

        if (dx * dx + dy * dy < PATH_REC_STEP_CM * PATH_REC_STEP_CM) {
            return;
        }
    }
    s_pts[s_n].x_mm = (int16_t)lroundf(x_cm * 10.0f);
    s_pts[s_n].y_mm = (int16_t)lroundf(y_cm * 10.0f);
    s_n++;
    s_last_x = x_cm;
    s_last_y = y_cm;
}
