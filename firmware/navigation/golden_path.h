/* The Run-2 trajectory through the 17 published static cubes.
 *
 * The table lives in golden_path_data.c, generated offline by
 * firmware/tools/gen_golden_path.py with the simulator's planner. Points are
 * equally spaced, so arc length = index * step.
 *
 * Frame: the START frame. (0, 0) is the axle centre at the moment the run
 * starts, +Y is where the nose points, +X is to the right - the arena axes
 * shifted by g_path_origin_arena, so no rotation is involved.
 */
#ifndef GOLDEN_PATH_H
#define GOLDEN_PATH_H

#include <stdint.h>

typedef struct {
    int16_t x_mm, y_mm;
} path_pt_t;

typedef struct {
    const path_pt_t *pts;
    const uint8_t   *vmax_cms;       /* curvature speed limit per point */
    const uint16_t  *ckpt_s_mm;      /* arc length of each resume checkpoint */
    uint16_t n;
    uint16_t step_mm;
} path_t;

extern const path_t    g_golden_path;
extern const path_pt_t g_path_origin_arena;     /* where (0, 0) sits on the arena: place the car here */
extern const path_pt_t g_static_cubes[];        /* cube centres, start frame */
extern const uint8_t   g_static_cube_count;
/* Run-2 candidate spots (start frame) and one pre-computed bypass route per
 * spot: a full start->goal alternative that also dodges the cube drawn onto
 * that spot. A matching unexplained forward ToF return swaps the tracker to
 * g_bypass_paths[k] while the car keeps rolling. */
extern const uint8_t   g_bypass_count;
extern const path_pt_t g_candidate_spots[];
extern const path_t    g_bypass_paths[];
/* Checkpoint 0 is the start; checkpoint k is the pose right after the whole
 * car has crossed part line k - where the rules put it back after a "chinh xe". */
extern const uint8_t   g_path_num_checkpoints;

float path_length_cm(const path_t *path);
void  path_point_at(const path_t *path, float s_cm, float *x_cm, float *y_cm);
float path_heading_at(const path_t *path, float s_cm);

/* Signed discrete curvature at sample i (1/cm, + = left): circumcircle of
 * pts[i-1..i+1]. 0 where the table is straight or degenerate. */
float path_curv_at(const path_t *path, uint16_t i);

/* Speed cap at arc length s: the table limit and, when a_lat_cms2 > 0, the
 * lateral limit sqrt(a_lat / |curvature|) from the local geometry. */
float path_vmax_at(const path_t *path, float s_cm, float a_lat_cms2);

/* Direction of travel along the U at an arena point (cm, rad): rule 5 puts a
 * restarted car nose along the lane, not along the path. */
float path_lane_heading(float x_cm, float y_cm);

/* Arc length of the point on the path closest to (x, y), searched between
 * s_from and s_to. dist_cm (optional) receives the distance to it. */
float path_project(const path_t *path, float x_cm, float y_cm, float s_from, float s_to, float *dist_cm);

#endif
