#include "golden_path.h"

#include <math.h>

float path_length_cm(const path_t *path) { return (float)(path->n - 1U) * (float)path->step_mm * 0.1f; }

/* Segment index and fraction for an arc length, clamped to the path. */
static uint16_t locate(const path_t *path, float s_cm, float *frac)
{
    float f = s_cm * 10.0f / (float)path->step_mm;

    if (f <= 0.0f) {
        *frac = 0.0f;
        return 0;
    }
    if (f >= (float)(path->n - 1U)) {
        *frac = 1.0f;
        return (uint16_t)(path->n - 2U);
    }
    uint16_t i = (uint16_t)f;
    *frac = f - (float)i;
    return i;
}

void path_point_at(const path_t *path, float s_cm, float *x_cm, float *y_cm)
{
    float t;
    uint16_t i = locate(path, s_cm, &t);
    const path_pt_t *a = &path->pts[i], *b = &path->pts[i + 1U];

    *x_cm = 0.1f * ((float)a->x_mm + t * (float)(b->x_mm - a->x_mm));
    *y_cm = 0.1f * ((float)a->y_mm + t * (float)(b->y_mm - a->y_mm));
}

float path_heading_at(const path_t *path, float s_cm)
{
    float t;
    uint16_t i = locate(path, s_cm, &t);
    const path_pt_t *a = &path->pts[i], *b = &path->pts[i + 1U];

    return atan2f((float)(b->y_mm - a->y_mm), (float)(b->x_mm - a->x_mm));
}

/* Circumcircle curvature through three consecutive table points, in 1/cm.
 * On a 8.5 cm arc sampled every 2 cm this reads back the true radius to
 * better than 1 %, straight segments give ~0. */
float path_curv_at(const path_t *path, uint16_t i)
{
    float v1x, v1y, v2x, v2y, cross, den;

    if (path == NULL || path->pts == NULL || path->n < 3U) {
        return 0.0f;
    }
    if (i < 1U) {
        i = 1U;
    }
    if (i > path->n - 2U) {
        i = (uint16_t)(path->n - 2U);
    }
    v1x = 0.1f * (float)(path->pts[i].x_mm - path->pts[i - 1U].x_mm);
    v1y = 0.1f * (float)(path->pts[i].y_mm - path->pts[i - 1U].y_mm);
    v2x = 0.1f * (float)(path->pts[i + 1U].x_mm - path->pts[i].x_mm);
    v2y = 0.1f * (float)(path->pts[i + 1U].y_mm - path->pts[i].y_mm);

    cross = v1x * v2y - v1y * v2x;
    den = sqrtf(v1x * v1x + v1y * v1y) * sqrtf(v2x * v2x + v2y * v2y) *
          sqrtf((v1x + v2x) * (v1x + v2x) + (v1y + v2y) * (v1y + v2y));
    if (den < 1e-6f) {
        return 0.0f;
    }
    return 2.0f * cross / den;
}

float path_vmax_at(const path_t *path, float s_cm, float a_lat_cms2)
{
    float t;
    uint16_t i = locate(path, s_cm, &t);
    uint8_t a = path->vmax_cms[i], b = path->vmax_cms[i + 1U];
    float vmax = (float)(a < b ? a : b);

    if (a_lat_cms2 > 1.0f) {
        /* The table stores integer millimetres, so a single circumcircle
         * reads noisy (radius +/- 20 % at a 2 cm sample step). Take the most
         * conservative of three samples: the cap may sit ~10 % low, never
         * meaningfully above the true lateral limit. */
        float k = fabsf(path_curv_at(path, i));
        float k_prev = fabsf(path_curv_at(path, i > 0U ? (uint16_t)(i - 1U) : 0U));   /* uint16 wrap read the path's end */
        float k_next = fabsf(path_curv_at(path, i + 1U));

        if (k_prev > k) {
            k = k_prev;
        }
        if (k_next > k) {
            k = k_next;
        }
        if (k > 1e-4f) {
            float v_lat = sqrtf(a_lat_cms2 / k);

            if (v_lat < vmax) {
                vmax = v_lat;
            }
        }
    }
    return vmax;
}

float path_lane_heading(float x_cm, float y_cm)
{
    if (x_cm < 60.0f) {
        return y_cm <= 60.0f ? 1.5707963f : atan2f(y_cm - 60.0f, x_cm - 60.0f) - 1.5707963f;
    }
    if (x_cm <= 120.0f) {
        return 0.0f;
    }
    return y_cm <= 60.0f ? -1.5707963f : atan2f(y_cm - 60.0f, x_cm - 120.0f) - 1.5707963f;
}

float path_project(const path_t *path, float x_cm, float y_cm, float s_from, float s_to, float *dist_cm)
{
    float step = (float)path->step_mm * 0.1f;
    float t;
    uint16_t i0 = locate(path, s_from, &t);
    uint16_t i1 = locate(path, s_to, &t);
    float best_d2 = 1e12f, best_s = (float)i0 * step;

    for (uint16_t i = i0; i <= i1; i++) {
        float ax = 0.1f * (float)path->pts[i].x_mm, ay = 0.1f * (float)path->pts[i].y_mm;
        float ex = 0.1f * (float)path->pts[i + 1U].x_mm - ax, ey = 0.1f * (float)path->pts[i + 1U].y_mm - ay;
        float l2 = ex * ex + ey * ey;
        float u = l2 > 1e-6f ? ((x_cm - ax) * ex + (y_cm - ay) * ey) / l2 : 0.0f;

        if (u < 0.0f) {
            u = 0.0f;
        } else if (u > 1.0f) {
            u = 1.0f;
        }
        float dx = x_cm - (ax + u * ex), dy = y_cm - (ay + u * ey);
        float d2 = dx * dx + dy * dy;
        if (d2 < best_d2) {
            best_d2 = d2;
            best_s = ((float)i + u) * step;
        }
    }
    if (dist_cm) {
        *dist_cm = sqrtf(best_d2);
    }
    return best_s;
}
