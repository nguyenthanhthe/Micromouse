/* Pure-pursuit path tracker. */
#ifndef PURE_PURSUIT_H
#define PURE_PURSUIT_H

#include <stdbool.h>

#include "odometry.h"
#include "path_library_9cases.h"

typedef struct {
    const path_t *path;
    float s;              /* arc length of the robot's projection on the path, cm */
} pure_pursuit_t;

typedef struct {
    float curvature;      /* 1/cm, positive = turn left */
    float heading_err;    /* bearing of the lookahead point in the robot frame, rad */
    float cross_track;    /* distance from the path, cm */
    float s;
    float remaining;      /* cm to the end of the path */
    bool  done;
} pure_pursuit_out_t;

/* Attach a path. The projection is searched within +-window_cm of s_hint, so
 * switching between two paths that share their route keeps the progress. */
void pure_pursuit_set_path(pure_pursuit_t *pp, const path_t *path, const pose_t *pose, float s_hint, float window_cm);
void pure_pursuit_update(pure_pursuit_t *pp, const pose_t *pose, float lookahead_cm, pure_pursuit_out_t *out);

#endif
