/* Taught path recorder: while the operator drives lap 1 by pad, keep one
 * odometry point every PATH_REC_STEP_CM in a static table. The PC turns it into
 * the lap 2 path (firmware/tools/gen_golden_path.py --taught). RAM only: the
 * path reaches the car again as a normal flashed table.
 */
#ifndef PATH_REC_H
#define PATH_REC_H

#include <stdbool.h>
#include <stdint.h>

#include "golden_path.h"

#define PATH_REC_MAX     512U    /* 10 m at the 2 cm step; lap 1 is about 3 m */
#define PATH_REC_STEP_CM 2.0f

void path_rec_start(void);       /* forget the old path and start recording */
void path_rec_stop(void);
bool path_rec_active(void);
void path_rec_feed(float x_cm, float y_cm);
uint16_t path_rec_count(void);
const path_pt_t *path_rec_points(void);

#endif
