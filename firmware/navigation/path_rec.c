#include "path_rec.h"

#include <math.h>

#define BUILD_MIN_POINTS   5U      /* 10 cm: anything shorter is a stray button press */
#define BUILD_STEP_MM      20U     /* equal spacing the tracker needs: arc = index * step */
#define SMOOTH_HALF        4       /* +-8 cm moving average, same as gen_golden_path.py */
#define SMOOTH_PASSES      2
#define REVERSE_SPAN       2U      /* compare 4 cm chords, single 2 cm steps are noise */
#define REVERSE_COS        (-0.5f) /* sharper than 120 deg: the car backed up */
#define VMAX_TABLE_CMS     45U     /* path_vmax_at() adds the live lateral limit on top */

static path_pt_t s_pts[PATH_REC_MAX];
static uint16_t s_n;
static bool s_on;
static float s_last_x, s_last_y;

static path_pt_t s_tmp[2][PATH_REC_MAX];
static path_pt_t s_out[PATH_REC_MAX];
static uint8_t s_vmax[PATH_REC_MAX];
static const uint16_t s_ckpt[1] = { 0U };
static path_t s_view;
static bool s_valid;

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

static void publish(uint16_t n)
{
    for (uint16_t i = 0U; i < n; i++) {
        s_vmax[i] = VMAX_TABLE_CMS;
    }
    s_view.pts = s_out;
    s_view.vmax_cms = s_vmax;
    s_view.ckpt_s_mm = s_ckpt;
    s_view.n = n;
    s_view.step_mm = BUILD_STEP_MM;
    s_valid = true;
}

/* Moving average; the window shrinks at both ends, so the ends stay pinned. */
static void smooth(const path_pt_t *in, path_pt_t *out, uint16_t n)
{
    for (int i = 0; i < (int)n; i++) {
        int w = SMOOTH_HALF;
        int32_t sx = 0, sy = 0;

        if (w > i) {
            w = i;
        }
        if (w > (int)n - 1 - i) {
            w = (int)n - 1 - i;
        }
        for (int k = i - w; k <= i + w; k++) {
            sx += in[k].x_mm;
            sy += in[k].y_mm;
        }
        out[i].x_mm = (int16_t)lroundf((float)sx / (float)(2 * w + 1));
        out[i].y_mm = (int16_t)lroundf((float)sy / (float)(2 * w + 1));
    }
}

const char *path_rec_build(void)
{
    if (s_n < BUILD_MIN_POINTS) {
        return "too short";
    }
    for (uint16_t i = REVERSE_SPAN; i + REVERSE_SPAN < s_n; i++) {
        float ax = (float)(s_pts[i].x_mm - s_pts[i - REVERSE_SPAN].x_mm);
        float ay = (float)(s_pts[i].y_mm - s_pts[i - REVERSE_SPAN].y_mm);
        float bx = (float)(s_pts[i + REVERSE_SPAN].x_mm - s_pts[i].x_mm);
        float by = (float)(s_pts[i + REVERSE_SPAN].y_mm - s_pts[i].y_mm);
        float la = sqrtf(ax * ax + ay * ay), lb = sqrtf(bx * bx + by * by);

        if (la > 1.0f && lb > 1.0f && (ax * bx + ay * by) / (la * lb) < REVERSE_COS) {
            return "the car backed up: drive it again without reversing";
        }
    }

    const path_pt_t *in = s_pts;
    for (int p = 0; p < SMOOTH_PASSES; p++) {
        smooth(in, s_tmp[p], s_n);
        in = s_tmp[p];
    }

    /* Walk the smoothed polyline and emit one point per BUILD_STEP_MM. Fast
     * driving spaces raw points over 2 cm (70 raw gave 73 here), so the loop
     * has its own bound: a 3 m lap is far from the 10 m table. */
    uint16_t n = 0U;
    float next = 0.0f, walked = 0.0f;

    for (uint16_t i = 0U; i + 1U < s_n; i++) {
        float ax = (float)in[i].x_mm, ay = (float)in[i].y_mm;
        float ex = (float)in[i + 1U].x_mm - ax, ey = (float)in[i + 1U].y_mm - ay;
        float seg = sqrtf(ex * ex + ey * ey);

        while (seg > 1e-3f && next <= walked + seg && n < PATH_REC_MAX) {
            float t = (next - walked) / seg;

            s_out[n].x_mm = (int16_t)lroundf(ax + t * ex);
            s_out[n].y_mm = (int16_t)lroundf(ay + t * ey);
            n++;
            next += (float)BUILD_STEP_MM;
        }
        walked += seg;
    }
    if (n < 3U) {
        s_valid = false;
        return "too short";
    }
    publish(n);
    return NULL;
}

const path_t *path_rec_path(void) { return s_valid ? &s_view : NULL; }

uint32_t path_rec_crc(const path_pt_t *pts, uint16_t n)
{
    uint32_t h = 2166136261U;              /* FNV-1a */
    const uint8_t *b = (const uint8_t *)pts;

    for (uint32_t i = 0U; i < (uint32_t)n * (uint32_t)sizeof(path_pt_t); i++) {
        h = (h ^ b[i]) * 16777619U;
    }
    return h;
}

bool path_rec_load(const path_pt_t *pts, uint16_t n, uint32_t crc)
{
    if (n < 3U || n > PATH_REC_MAX || path_rec_crc(pts, n) != crc) {
        return false;
    }
    for (uint16_t i = 0U; i < n; i++) {
        s_out[i] = pts[i];
    }
    publish(n);
    return true;
}

void path_rec_clear(void) { s_valid = false; }
