#include "tof_voting.h"

#include <math.h>

#include "path_library_9cases.h"
#include "robot_config.h"

#define CUBE_HALF_CM      5.0f
#define MISS_BEHIND_CM    15.0f
#define ELIMINATE_MISSES  12

typedef struct {
    uint16_t hits[PATH_SPOTS_PER_BOX];
    uint16_t misses[PATH_SPOTS_PER_BOX];
    bool decided;
    uint8_t spot;
} vote_t;

static vote_t s_vote[BOX_COUNT];

static const float k_mount_x[TOF_COUNT] = TOF_MOUNT_X_CM;
static const float k_mount_y[TOF_COUNT] = TOF_MOUNT_Y_CM;
static const float k_mount_a[TOF_COUNT] = TOF_MOUNT_ANGLE_RAD;

void tof_voting_reset(void)
{
    for (int b = 0; b < BOX_COUNT; b++) {
        for (int i = 0; i < PATH_SPOTS_PER_BOX; i++) {
            s_vote[b].hits[i] = s_vote[b].misses[i] = 0;
        }
        s_vote[b].decided = false;
        s_vote[b].spot = 0;
    }
}

/* Where a cube sits in a sensor's field of view.
 * Returns false when it is behind the sensor. `range` is the distance to its
 * near face, `bearing` the angle of its centre off the beam axis, `half_width`
 * the angle the cube itself subtends to either side. */
static bool cube_in_view(float px, float py, float dx, float dy, const path_pt_t *cube,
                         float *range, float *bearing, float *half_width)
{
    float vx = 0.1f * (float)cube->x_mm - px, vy = 0.1f * (float)cube->y_mm - py;
    float along = vx * dx + vy * dy, lateral = vx * dy - vy * dx;
    float dist = sqrtf(vx * vx + vy * vy);

    if (along <= CUBE_HALF_CM) {
        return false;
    }
    *range = dist - CUBE_HALF_CM;
    *bearing = fabsf(atan2f(lateral, along));
    *half_width = atan2f(CUBE_HALF_CM, dist);
    return true;
}

static void evaluate(vote_t *v)
{
    uint8_t best = 0, second = 1;

    if (v->hits[second] > v->hits[best]) {
        best = 1;
        second = 0;
    }
    if (v->hits[2] > v->hits[best]) {
        second = best;
        best = 2;
    } else if (v->hits[2] > v->hits[second]) {
        second = 2;
    }
    if (v->hits[best] >= VOTE_MIN_HITS && v->hits[best] >= 2U * v->hits[second] + 2U) {
        v->decided = true;
        v->spot = best;
        return;
    }
    /* Elimination: two spots seen empty many times leave only the third. */
    uint8_t empty = 0, candidate = 0;
    for (uint8_t i = 0; i < PATH_SPOTS_PER_BOX; i++) {
        if (v->misses[i] >= ELIMINATE_MISSES && v->hits[i] <= 1U) {
            empty++;
        } else {
            candidate = i;
        }
    }
    if (empty == PATH_SPOTS_PER_BOX - 1 && v->misses[candidate] < 3U) {
        v->decided = true;
        v->spot = candidate;
    }
}

void tof_voting_feed(const pose_t *pose, uint8_t sensor, uint16_t range_mm)
{
    if (sensor >= TOF_COUNT) {
        return;
    }
    float c = cosf(pose->th), s = sinf(pose->th);
    float px = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor];
    float py = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor];
    float a = pose->th + k_mount_a[sensor];
    float dx = cosf(a), dy = sinf(a);
    bool valid = range_mm <= TOF_MAX_VALID_MM;
    float r = 0.1f * (float)range_mm;
    float range, bearing, half_width;

    /* A return that a known static cube explains says nothing about the boxes. */
    for (uint8_t i = 0; valid && i < g_static_cube_count; i++) {
        if (cube_in_view(px, py, dx, dy, &g_static_cubes[i], &range, &bearing, &half_width) &&
            bearing <= TOF_HALF_FOV_RAD + half_width && fabsf(r - range) <= VOTE_HIT_TOL_CM) {
            return;
        }
    }

    /* Which candidate spots could this return have come from? */
    bool match[BOX_COUNT][PATH_SPOTS_PER_BOX] = { { false } };
    bool box_match[BOX_COUNT] = { false, false };

    for (int b = 0; valid && b < BOX_COUNT; b++) {
        const path_pt_t *spots = (b == BOX_A) ? g_box_a_spots : g_box_b_spots;

        for (int i = 0; i < PATH_SPOTS_PER_BOX; i++) {
            if (cube_in_view(px, py, dx, dy, &spots[i], &range, &bearing, &half_width) && range <= VOTE_MAX_RANGE_CM &&
                bearing <= TOF_HALF_FOV_RAD + half_width && fabsf(r - range) <= VOTE_HIT_TOL_CM) {
                if (s_vote[b].decided) {
                    if (s_vote[b].spot == i) {
                        return;                  /* the cube already located explains it */
                    }
                } else {
                    match[b][i] = true;
                    box_match[b] = true;
                }
            }
        }
    }
    /* Both boxes can be in the cone at the same distance (there are no walls
     * between them): such a return cannot be attributed, so it is dropped. */
    bool ambiguous = box_match[BOX_A] && box_match[BOX_B];

    for (int b = 0; b < BOX_COUNT; b++) {
        vote_t *v = &s_vote[b];
        const path_pt_t *spots = (b == BOX_A) ? g_box_a_spots : g_box_b_spots;
        bool changed = false;

        if (v->decided) {
            continue;
        }
        for (int i = 0; i < PATH_SPOTS_PER_BOX; i++) {
            if (match[b][i]) {
                if (!ambiguous) {
                    v->hits[i]++;
                    changed = true;
                }
            } else if (cube_in_view(px, py, dx, dy, &spots[i], &range, &bearing, &half_width) &&
                       bearing <= 0.5f * TOF_HALF_FOV_RAD && range <= VOTE_MISS_MAX_RANGE_CM &&
                       (!valid || r > range + MISS_BEHIND_CM)) {
                /* The spot is squarely in the beam and the beam went past it. */
                v->misses[i]++;
                changed = true;
            }
        }
        if (changed) {
            evaluate(v);
        }
    }
}

bool tof_voting_decided(box_t box) { return s_vote[box].decided; }
uint8_t tof_voting_spot(box_t box) { return s_vote[box].spot; }

uint8_t tof_voting_force(box_t box, uint8_t fallback)
{
    vote_t *v = &s_vote[box];

    if (!v->decided) {
        /* Hits count for a spot, sightings of it empty count against; a spot
         * never observed scores 0. Ties go to the fallback. */
        uint8_t best = fallback < PATH_SPOTS_PER_BOX ? fallback : 0U;
        int best_score = 2 * (int)v->hits[best] - (int)v->misses[best];

        for (uint8_t i = 0; i < PATH_SPOTS_PER_BOX; i++) {
            int score = 2 * (int)v->hits[i] - (int)v->misses[i];
            if (score > best_score) {
                best_score = score;
                best = i;
            }
        }
        v->decided = true;
        v->spot = best;
    }
    return v->spot;
}

void tof_voting_counts(box_t box, uint16_t hits[3], uint16_t misses[3])
{
    for (int i = 0; i < PATH_SPOTS_PER_BOX; i++) {
        hits[i] = s_vote[box].hits[i];
        misses[i] = s_vote[box].misses[i];
    }
}

void tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm)
{
    float c = cosf(pose->th), s = sinf(pose->th);
    float a = pose->th + k_mount_a[sensor];
    float r = 0.1f * (float)range_mm;

    *x_cm = pose->x + c * k_mount_x[sensor] - s * k_mount_y[sensor] + r * cosf(a);
    *y_cm = pose->y + s * k_mount_x[sensor] + c * k_mount_y[sensor] + r * sinf(a);
}
