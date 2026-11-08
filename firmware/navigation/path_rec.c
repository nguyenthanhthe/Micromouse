#include "path_rec.h"

#include <math.h>

#include "params.h"

#define BUILD_MIN_POINTS   5U      /* 10 cm: anything shorter is a stray button press */
#define BUILD_STEP_MM      20U     /* equal spacing the tracker needs: arc = index * step */
#define SMOOTH_HALF        4       /* +-8 cm moving average, same as gen_golden_path.py */
#define SMOOTH_PASSES      2
#define REVERSE_SPAN       2U      /* compare 4 cm chords, single 2 cm steps are noise */
#define REVERSE_COS        (-0.5f) /* sharper than 120 deg: the car backed up */
#define VMAX_TABLE_CMS     45U     /* path_vmax_at() adds the live lateral limit on top */

/* ToF fix. The window applies to what was taught: a car that drifted away from
 * the object reads further than that, which is exactly the case to correct. */
#define FIX_MIN_MM         30
#define FIX_MAX_MM         500     /* replay 3 had one usable stretch with 300: too late to help */
#define FIX_MAX_DIFF_MM    60      /* more than this is a different object, not an offset */
#define FIX_SPAN           2       /* +-4 cm along the path */
#define FIX_MAX_SLOPE_MM   140     /* steeper is an edge; the approach to the box measured about 130 */
#define FIX_SIN_RAY        0.64f   /* sin 40 deg: a surface square to the ray, the smallest offset that fits */
#define FIX_MAX_STEP_CM    0.2f
/* Along-track fix from a front sensor (the open-floor stand-in for the
 * micromouse-hust near_wall() back-off): only while the taught reading falls as
 * fast as the car drives, i.e. a face straight ahead. Per 2*FIX_SPAN points. */
#define FWD_SLOPE_MM       (2 * FIX_SPAN * (int)BUILD_STEP_MM)
#define FWD_SLOPE_MIN_MM   (FWD_SLOPE_MM * 6 / 10)
#define FWD_SLOPE_MAX_MM   (FWD_SLOPE_MM * 14 / 10)
#define START_SIDES_MM     20      /* both diagonals must agree on the start offset to this */

/* Detour. How wide comes from params: the car can not see the tape. */
#define DETOUR_PAST_CM       13.0f   /* the hit is the near face: clear a 10 cm cube and the tail */
#define DETOUR_LEAD_CM       3.0f    /* be out wide before the near face: the corner fillet cuts inward */
#define DETOUR_REJOIN_MIN_CM 20.0f
#define DETOUR_REJOIN_GAP_CM 8.0f    /* the rejoin point must lie this far past the side leg */
#define DETOUR_REJOIN_MAX_CM 35.0f   /* further than this skips stretches nobody drove: give up instead */
#define DETOUR_MIN_ROOM_MM   150U
#define DETOUR_NONE_MM       600     /* what "sees nothing" counts as */
#define DETOUR_DRIFT_MM      30      /* below this the car is where it was taught */
#define DETOUR_LOOK_CM       8       /* taught readings around s, either way */
#define FRONT_LOOK_PTS       3       /* +-6 cm along the path */
#define FRONT_SAME_MM        60      /* a taught reading this close is the same object */
#define FENCE_WINDOW_CM      40.0f   /* never measure against the far side of a U */

static path_pt_t s_pts[PATH_REC_MAX];
static uint8_t s_raw_tof[4][PATH_REC_MAX];
static uint8_t s_tof_now[4] = { PATH_REC_TOF_NONE, PATH_REC_TOF_NONE, PATH_REC_TOF_NONE, PATH_REC_TOF_NONE };
static uint16_t s_n;
static bool s_on;
static float s_last_x, s_last_y;

static path_pt_t s_tmp[2][PATH_REC_MAX];
static path_rec_image_t s_img;
static uint8_t s_vmax[PATH_REC_MAX];
static const uint16_t s_ckpt[1] = { 0U };
static path_t s_view;
static bool s_valid;

static uint8_t tof_code(uint16_t mm)
{
    return (mm < FIX_MIN_MM || mm > FIX_MAX_MM) ? PATH_REC_TOF_NONE : (uint8_t)(mm / 2U);
}

void path_rec_set_tof(uint16_t left_mm, uint16_t right_mm, uint16_t front_l_mm, uint16_t front_r_mm)
{
    s_tof_now[0] = tof_code(left_mm);
    s_tof_now[1] = tof_code(right_mm);
    s_tof_now[PATH_REC_TOF_FRONT_L] = tof_code(front_l_mm);
    s_tof_now[PATH_REC_TOF_FRONT_R] = tof_code(front_r_mm);
}

void path_rec_start(void)
{
    s_n = 0U;
    for (unsigned k = 0U; k < 4U; k++) {
        s_tof_now[k] = PATH_REC_TOF_NONE;
    }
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
    for (unsigned k = 0U; k < 4U; k++) {
        s_raw_tof[k][s_n] = s_tof_now[k];
    }
    s_n++;
    s_last_x = x_cm;
    s_last_y = y_cm;
}

static void publish(uint16_t n)
{
    for (uint16_t i = 0U; i < n; i++) {
        s_vmax[i] = VMAX_TABLE_CMS;
    }
    s_view.pts = s_img.pts;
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

            uint16_t near = t < 0.5f ? i : (uint16_t)(i + 1U);

            s_img.pts[n].x_mm = (int16_t)lroundf(ax + t * ex);
            s_img.pts[n].y_mm = (int16_t)lroundf(ay + t * ey);
            for (unsigned k = 0U; k < 4U; k++) {
                s_img.tof[k][n] = s_raw_tof[k][near];
            }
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

const path_rec_image_t *path_rec_image(void) { return &s_img; }

uint32_t path_rec_crc(const path_rec_image_t *img)
{
    uint32_t h = 2166136261U;              /* FNV-1a */
    const uint8_t *b = (const uint8_t *)img;

    for (uint32_t i = 0U; i < (uint32_t)sizeof(*img); i++) {
        h = (h ^ b[i]) * 16777619U;
    }
    return h;
}

bool path_rec_load(const path_rec_image_t *img, uint16_t n, uint32_t crc)
{
    if (n < 3U || n > PATH_REC_MAX || path_rec_crc(img) != crc) {
        return false;
    }
    s_img = *img;
    publish(n);
    return true;
}

void path_rec_clear(void) { s_valid = false; }

static int live_mm(uint16_t mm) { return mm >= DETOUR_NONE_MM ? DETOUR_NONE_MM : (int)mm; }

/* Nearest thing taught on this side around s, in mm. */
static int taught_near_mm(uint8_t side, float s_cm)
{
    int i0 = (int)lroundf((s_cm - (float)DETOUR_LOOK_CM) * 10.0f / (float)BUILD_STEP_MM);
    int i1 = (int)lroundf((s_cm + (float)DETOUR_LOOK_CM) * 10.0f / (float)BUILD_STEP_MM);
    int best = DETOUR_NONE_MM;

    if (i0 < 0) {
        i0 = 0;
    }
    if (i1 > (int)s_view.n - 1) {
        i1 = (int)s_view.n - 1;
    }
    for (int i = i0; i <= i1; i++) {
        if (s_img.tof[side][i] != PATH_REC_TOF_NONE && 2 * (int)s_img.tof[side][i] < best) {
            best = 2 * (int)s_img.tof[side][i];
        }
    }
    return best;
}

bool path_rec_front_unexpected(uint8_t front, float s_cm, uint16_t range_mm)
{
    if (!s_valid || (front != PATH_REC_TOF_FRONT_L && front != PATH_REC_TOF_FRONT_R)) {
        return false;
    }
    int c = (int)lroundf(s_cm * 10.0f / (float)BUILD_STEP_MM);

    for (int i = c - FRONT_LOOK_PTS; i <= c + FRONT_LOOK_PTS; i++) {
        if (i < 0 || i >= (int)s_view.n || s_img.tof[front][i] == PATH_REC_TOF_NONE) {
            continue;
        }
        int d = (int)range_mm - 2 * (int)s_img.tof[front][i];

        if (d >= -FRONT_SAME_MM && d <= FRONT_SAME_MM) {
            return false;
        }
    }
    return true;
}

/* How far a point lies from the stretch of taught path around s. */
static float fence_dist(float x, float y, float s_cm)
{
    float d;

    (void)path_project(&s_view, x, y, s_cm - FENCE_WINDOW_CM, s_cm + FENCE_WINDOW_CM, &d);
    return d;
}

int path_rec_detour_side(float s_cm, uint16_t left_mm, uint16_t right_mm)
{
    int side;

    if (!s_valid) {
        return 0;
    }
    int l = live_mm(left_mm), r = live_mm(right_mm);
    int drift = (l - taught_near_mm(0U, s_cm)) - (r - taught_near_mm(1U, s_cm));

    if (drift > DETOUR_DRIFT_MM) {
        side = 1;                       /* further from the left than taught: the car is right of the path */
    } else if (drift < -DETOUR_DRIFT_MM) {
        side = -1;
    } else if (l == r) {
        side = 1;
    } else {
        side = l > r ? 1 : -1;
    }
    return (side > 0 ? l : r) >= (int)DETOUR_MIN_ROOM_MM ? side : 0;
}

bool path_rec_detour_line(float x, float y, float th, float hx, float hy, int side,
                          path_pt_t line[PATH_REC_DETOUR_WP], float *s_rejoin_cm)
{
    if (!s_valid || (side != 1 && side != -1)) {
        return false;
    }
    float c = cosf(th), s = sinf(th);
    float wide = params()->detour_side_cm * (float)side;
    float ax = hx - s * wide - c * DETOUR_LEAD_CM;
    float ay = hy + c * wide - s * DETOUR_LEAD_CM;
    float bx = ax + c * (DETOUR_LEAD_CM + DETOUR_PAST_CM), by = ay + s * (DETOUR_LEAD_CM + DETOUR_PAST_CM);
    float len = path_length_cm(&s_view);
    float s_hit = path_project(&s_view, hx, hy, 0.0f, len, NULL);

    if (fence_dist(ax, ay, s_hit) > params()->fence_cm || fence_dist(bx, by, s_hit) > params()->fence_cm) {
        return false;
    }
    /* Along the path, not along the car: on an S a car pointing 40 deg off finds
     * "past the obstacle" 70 cm further on, across stretches never driven. */
    float tan = path_heading_at(&s_view, s_hit);
    float tc = cosf(tan), ts = sinf(tan);
    float past = bx * tc + by * ts + DETOUR_REJOIN_GAP_CM;

    for (float rs = s_hit + DETOUR_REJOIN_MIN_CM;; rs += 2.0f) {
        float rx, ry;

        if (rs > len || rs > s_hit + DETOUR_REJOIN_MAX_CM) {
            return false;
        }
        path_point_at(&s_view, rs, &rx, &ry);
        if (rx * tc + ry * ts >= past) {
            line[0].x_mm = (int16_t)lroundf(x * 10.0f);
            line[0].y_mm = (int16_t)lroundf(y * 10.0f);
            line[1].x_mm = (int16_t)lroundf(ax * 10.0f);
            line[1].y_mm = (int16_t)lroundf(ay * 10.0f);
            line[2].x_mm = (int16_t)lroundf(bx * 10.0f);
            line[2].y_mm = (int16_t)lroundf(by * 10.0f);
            line[3].x_mm = (int16_t)lroundf(rx * 10.0f);
            line[3].y_mm = (int16_t)lroundf(ry * 10.0f);
            *s_rejoin_cm = rs;
            return true;
        }
    }
}

float path_rec_tof_fix(uint8_t side, float s_cm, uint16_t range_mm)
{
    if (!s_valid || side > 1U || s_cm < 0.0f || range_mm < FIX_MIN_MM || range_mm >= 8190U) {
        return 0.0f;
    }
    int i = (int)lroundf(s_cm * 10.0f / (float)BUILD_STEP_MM);

    if (i < FIX_SPAN || i + FIX_SPAN >= (int)s_view.n) {
        return 0.0f;
    }
    const uint8_t *tof = s_img.tof[side];
    if (tof[i] == PATH_REC_TOF_NONE || tof[i - FIX_SPAN] == PATH_REC_TOF_NONE || tof[i + FIX_SPAN] == PATH_REC_TOF_NONE) {
        return 0.0f;
    }
    int slope_mm = 2 * ((int)tof[i + FIX_SPAN] - (int)tof[i - FIX_SPAN]);
    int diff_mm = (int)range_mm - 2 * (int)tof[i];

    if (slope_mm > FIX_MAX_SLOPE_MM || slope_mm < -FIX_MAX_SLOPE_MM ||
        diff_mm > FIX_MAX_DIFF_MM || diff_mm < -FIX_MAX_DIFF_MM) {
        return 0.0f;
    }
    /* Reading short on the left means the car is left of where it was taught. */
    float offset_cm = 0.1f * (float)diff_mm * FIX_SIN_RAY * (side == 0U ? -1.0f : 1.0f);

    return fminf(fmaxf(params()->fix_gain * offset_cm, -FIX_MAX_STEP_CM), FIX_MAX_STEP_CM);
}

float path_rec_front_fix(uint8_t front, float s_cm, uint16_t range_mm)
{
    if (!s_valid || (front != PATH_REC_TOF_FRONT_L && front != PATH_REC_TOF_FRONT_R) || s_cm < 0.0f ||
        range_mm < FIX_MIN_MM || range_mm > FIX_MAX_MM) {
        return 0.0f;
    }
    int i = (int)lroundf(s_cm * 10.0f / (float)BUILD_STEP_MM);

    if (i < FIX_SPAN || i + FIX_SPAN >= (int)s_view.n) {
        return 0.0f;
    }
    const uint8_t *tof = s_img.tof[front];
    if (tof[i] == PATH_REC_TOF_NONE || tof[i - FIX_SPAN] == PATH_REC_TOF_NONE || tof[i + FIX_SPAN] == PATH_REC_TOF_NONE ||
        !(tof[i - FIX_SPAN] > tof[i] && tof[i] > tof[i + FIX_SPAN])) {
        return 0.0f;                 /* not a face the car was closing on */
    }
    int fall_mm = 2 * ((int)tof[i - FIX_SPAN] - (int)tof[i + FIX_SPAN]);
    int diff_mm = (int)range_mm - 2 * (int)tof[i];

    if (fall_mm < FWD_SLOPE_MIN_MM || fall_mm > FWD_SLOPE_MAX_MM || diff_mm > FIX_MAX_DIFF_MM || diff_mm < -FIX_MAX_DIFF_MM) {
        return 0.0f;
    }
    /* Reading short means the car is further along than the odometry says. */
    float ahead_cm = -0.1f * (float)diff_mm * (float)FWD_SLOPE_MM / (float)fall_mm;

    return fminf(fmaxf(params()->fix_gain * ahead_cm, -FIX_MAX_STEP_CM), FIX_MAX_STEP_CM);
}

/* One taught point-0 reading against a live one, in mm; INT32_MIN when unusable. */
static int start_diff_mm(unsigned k, uint16_t live_mm)
{
    if (s_img.tof[k][0] == PATH_REC_TOF_NONE || live_mm < FIX_MIN_MM || live_mm > FIX_MAX_MM) {
        return INT32_MIN;
    }
    int d = (int)live_mm - 2 * (int)s_img.tof[k][0];

    return (d > FIX_MAX_DIFF_MM || d < -FIX_MAX_DIFF_MM) ? INT32_MIN : d;
}

uint8_t path_rec_start_offset(const uint16_t live_mm[4], float *lat_cm, float *fwd_cm)
{
    uint8_t got = 0U;

    *lat_cm = *fwd_cm = 0.0f;
    if (!s_valid) {
        return 0U;
    }
    int dl = start_diff_mm(0U, live_mm[0]), dr = start_diff_mm(1U, live_mm[1]);
    float ll = dl == INT32_MIN ? 0.0f : -0.1f * (float)dl * FIX_SIN_RAY;   /* + = car is left */
    float lr = dr == INT32_MIN ? 0.0f : 0.1f * (float)dr * FIX_SIN_RAY;

    if (dl != INT32_MIN && dr != INT32_MIN) {
        if (fabsf(ll - lr) * 10.0f <= (float)START_SIDES_MM) {
            *lat_cm = 0.5f * (ll + lr);
            got |= PATH_REC_START_LAT;
        }                            /* else they disagree: turned, or a moved object */
    } else if (dl != INT32_MIN || dr != INT32_MIN) {
        *lat_cm = ll + lr;
        got |= PATH_REC_START_LAT;
    }
    int fl = start_diff_mm(PATH_REC_TOF_FRONT_L, live_mm[PATH_REC_TOF_FRONT_L]);
    int fr = start_diff_mm(PATH_REC_TOF_FRONT_R, live_mm[PATH_REC_TOF_FRONT_R]);
    int nf = (fl != INT32_MIN) + (fr != INT32_MIN);

    if (nf > 0) {
        *fwd_cm = -0.1f * (float)((fl != INT32_MIN ? fl : 0) + (fr != INT32_MIN ? fr : 0)) / (float)nf;
        got |= PATH_REC_START_FWD;
    }
    return got;
}
