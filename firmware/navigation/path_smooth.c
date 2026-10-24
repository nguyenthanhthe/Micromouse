#include "path_smooth.h"

#include <math.h>

#include "robot_config.h"

#define MIN_FILLET_RAD 0.02f   /* below this the joint counts as straight */
#define VMAX_UNLIMITED 255U

/* Emitter: walks the geometry and drops a sample every `step` of arc length,
 * so the spacing is uniform across straight and arc pieces alike. (px, py) is
 * the start of the current piece (end of the previous one) and s is the arc
 * length at that point - both are independent of which samples were emitted. */
typedef struct {
    path_smooth_t *o;
    uint16_t n;        /* samples emitted */
    float s;           /* arc length at the current piece start, cm */
    float next;        /* arc length of the next sample to emit, cm */
    float step;        /* sample spacing, cm */
    float px, py;      /* piece start point, cm */
} emitter_t;

static bool em_put(emitter_t *e, float x_cm, float y_cm, uint8_t vmax)
{
    if (e->n >= PATH_SMOOTH_MAX_PTS) {
        return false;
    }
    e->o->pts[e->n].x_mm = (int16_t)lroundf(x_cm * 10.0f);
    e->o->pts[e->n].y_mm = (int16_t)lroundf(y_cm * 10.0f);
    e->o->vmax_cms[e->n] = vmax;
    e->n++;
    return true;
}

/* Straight piece from the current piece start to (x_cm, y_cm), exclusive. */
static bool em_line(emitter_t *e, float x_cm, float y_cm)
{
    float dx = x_cm - e->px, dy = y_cm - e->py;
    float d = sqrtf(dx * dx + dy * dy);

    if (d > 1e-6f) {
        while (e->next <= e->s + d - 1e-6f) {
            float t = e->next - e->s;

            if (!em_put(e, e->px + t * dx / d, e->py + t * dy / d, VMAX_UNLIMITED)) {
                return false;
            }
            e->next += e->step;
        }
    }
    e->s += d;
    e->px = x_cm;
    e->py = y_cm;
    return true;
}

/* Arc piece of `phi` rad of sweep around (cx, cy) with radius r, turning
 * left when side > 0. th1 is the polar angle of the arc entry point, which
 * must coincide with the current piece start. vmax is baked from the lateral
 * limit at r. */
static bool em_arc(emitter_t *e, float cx, float cy, float r, float th1,
                   float side, float phi, uint8_t vmax)
{
    float arc_len = r * phi;
    float th_end = th1 + side * phi;

    if (arc_len > 1e-6f) {
        while (e->next <= e->s + arc_len - 1e-6f) {
            float th = th1 + side * phi * ((e->next - e->s) / arc_len);

            if (!em_put(e, cx + r * cosf(th), cy + r * sinf(th), vmax)) {
                return false;
            }
            e->next += e->step;
        }
    }
    e->s += arc_len;
    e->px = cx + r * cosf(th_end);       /* the arc ends exactly on T2 */
    e->py = cy + r * sinf(th_end);
    return true;
}

bool path_smooth_build(path_smooth_t *out, const path_pt_t *wp, uint16_t n_wp,
                       uint16_t step_mm, float radius_cm,
                       const uint8_t *ckpt_idx, uint8_t n_ckpt)
{
    emitter_t e;
    float t_prev;
    uint8_t ckpt_k;
    uint16_t j;

    if (out == NULL || wp == NULL || n_wp < 2U || step_mm == 0U ||
        radius_cm < 0.5f || n_ckpt > PATH_SMOOTH_MAX_CKPT ||
        (ckpt_idx == NULL && n_ckpt != 0U)) {
        return false;
    }
    e.o = out;
    e.n = 0U;
    e.s = 0.0f;
    e.step = 0.1f * (float)step_mm;
    if (e.step < 0.1f) {
        e.step = 0.1f;
    }
    e.next = e.step;
    e.px = 0.1f * (float)wp[0].x_mm;
    e.py = 0.1f * (float)wp[0].y_mm;
    out->n_ckpt = 0U;
    ckpt_k = 0U;
    t_prev = 0.0f;

    if (!em_put(&e, e.px, e.py, VMAX_UNLIMITED)) {
        return false;
    }
    while (ckpt_k < n_ckpt && ckpt_idx[ckpt_k] == 0U) {
        out->ckpt_s_mm[ckpt_k++] = 0U;
    }

    for (j = 1U; j + 1U < n_wp; j++) {
        float in_x = 0.1f * (float)(wp[j].x_mm - wp[j - 1U].x_mm);
        float in_y = 0.1f * (float)(wp[j].y_mm - wp[j - 1U].y_mm);
        float out_x = 0.1f * (float)(wp[j + 1U].x_mm - wp[j].x_mm);
        float out_y = 0.1f * (float)(wp[j + 1U].y_mm - wp[j].y_mm);
        float l_in = sqrtf(in_x * in_x + in_y * in_y);
        float l_out = sqrtf(out_x * out_x + out_y * out_y);
        float cross, dot, phi, tan_half, t, r, side;
        float t1x, t1y, nx, ny, cx, cy, th1;

        if (l_in < 1e-4f || l_out < 1e-4f) {
            return false;                    /* repeated waypoint */
        }
        in_x /= l_in;
        in_y /= l_in;
        out_x /= l_out;
        out_y /= l_out;

        cross = in_x * out_y - in_y * out_x; /* + : turn left */
        dot = in_x * out_x + in_y * out_y;
        phi = atan2f(fabsf(cross), dot);

        if (phi < MIN_FILLET_RAD) {
            if (!em_line(&e, 0.1f * (float)wp[j].x_mm, 0.1f * (float)wp[j].y_mm)) {
                return false;
            }
            t_prev = 0.0f;
            continue;
        }

        /* Tangent length from the vertex: t = R * tan(phi/2) (right triangle
         * vertex-tangent point-centre). Cap it so the fillets at both ends
         * of one leg can never overlap: corner j-1 already consumed t_prev
         * of this leg's start, so t <= l_in - t_prev (the next corner caps
         * itself against what this one leaves). */
        tan_half = tanf(0.5f * phi);
        t = radius_cm * tan_half;
        if (t > l_in - t_prev) {
            t = l_in - t_prev;
        }
        if (t > l_out) {
            t = l_out;
        }
        if (t < 0.5f * e.step) {             /* no room: pass straight through */
            if (!em_line(&e, 0.1f * (float)wp[j].x_mm, 0.1f * (float)wp[j].y_mm)) {
                return false;
            }
            t_prev = 0.0f;
            continue;
        }
        r = t / tan_half;                    /* shrunk radius R_eff */
        side = cross > 0.0f ? 1.0f : -1.0f;

        t1x = 0.1f * (float)wp[j].x_mm - in_x * t;
        t1y = 0.1f * (float)wp[j].y_mm - in_y * t;
        nx = -side * in_y;                   /* inward normal of the entry leg */
        ny = side * in_x;
        cx = t1x + r * nx;
        cy = t1y + r * ny;
        th1 = atan2f(t1y - cy, t1x - cx);

        if (!em_line(&e, t1x, t1y)) {
            return false;
        }
        while (ckpt_k < n_ckpt && ckpt_idx[ckpt_k] == j) {
            /* mid-arc: closest sampled point to the corner itself */
            out->ckpt_s_mm[ckpt_k++] = (uint16_t)lroundf(100.0f * (e.s + 0.5f * r * phi));
        }

        {
            float v_arc = sqrtf(A_LAT_MAX_CMS2 * r);
            uint8_t vmax = v_arc > (float)VMAX_UNLIMITED ? VMAX_UNLIMITED : (uint8_t)(v_arc < 1.0f ? 1.0f : v_arc);

            if (!em_arc(&e, cx, cy, r, th1, side, phi, vmax)) {
                return false;
            }
        }
        t_prev = t;
    }

    if (!em_line(&e, 0.1f * (float)wp[n_wp - 1U].x_mm, 0.1f * (float)wp[n_wp - 1U].y_mm)) {
        return false;
    }
    if (!em_put(&e, 0.1f * (float)wp[n_wp - 1U].x_mm, 0.1f * (float)wp[n_wp - 1U].y_mm,
                VMAX_UNLIMITED)) {
        return false;
    }
    while (ckpt_k < n_ckpt && ckpt_idx[ckpt_k] == n_wp - 1U) {
        out->ckpt_s_mm[ckpt_k++] = (uint16_t)lroundf(100.0f * e.s);
    }
    out->n_ckpt = ckpt_k;

    out->path.pts = out->pts;
    out->path.vmax_cms = out->vmax_cms;
    out->path.ckpt_s_mm = out->ckpt_s_mm;
    out->path.n = e.n;
    out->path.step_mm = step_mm;
    return e.n >= 2U;
}
