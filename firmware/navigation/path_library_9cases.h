/* The 3 x 3 = 9 precomputed Run-2 trajectories, one per (box A spot, box B spot).
 *
 * The tables live in path_library_9cases_data.c, generated offline by
 * firmware/tools/gen_path_library.py from the arena layout. Points are
 * equally spaced, so arc length = index * step.
 */
#ifndef PATH_LIBRARY_9CASES_H
#define PATH_LIBRARY_9CASES_H

#include <stdint.h>

#define PATH_SPOTS_PER_BOX 3

typedef struct {
    int16_t x_mm, y_mm;
} path_pt_t;

typedef struct {
    const path_pt_t *pts;
    const uint8_t   *vmax_cms;       /* curvature speed limit per point */
    const uint16_t  *ckpt_s_mm;      /* arc length of each resume checkpoint */
    uint16_t n;
    uint16_t step_mm;
    uint16_t s_commit_a_mm;          /* where this path first differs from another box-A choice */
    uint16_t s_commit_b_mm;          /* ... from another box-B choice */
} path_t;

extern const path_t    g_path_lib[PATH_SPOTS_PER_BOX][PATH_SPOTS_PER_BOX];
extern const path_pt_t g_box_a_spots[PATH_SPOTS_PER_BOX];   /* cube centres */
extern const path_pt_t g_box_b_spots[PATH_SPOTS_PER_BOX];
extern const path_pt_t g_static_cubes[];                    /* in course order */
extern const uint8_t   g_static_cube_count;
extern const uint8_t   g_path_num_checkpoints;              /* start + one per static cube */

const path_t *path_lib_get(uint8_t spot_a, uint8_t spot_b);

float path_length_cm(const path_t *path);
void  path_point_at(const path_t *path, float s_cm, float *x_cm, float *y_cm);
float path_heading_at(const path_t *path, float s_cm);
float path_vmax_at(const path_t *path, float s_cm);

/* Arc length of the point on the path closest to (x, y), searched between
 * s_from and s_to. dist_cm (optional) receives the distance to it. */
float path_project(const path_t *path, float x_cm, float y_cm, float s_from, float s_to, float *dist_cm);

#endif
