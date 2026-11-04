/* Taught path: while the operator drives lap 1 by pad, keep one odometry point
 * every PATH_REC_STEP_CM. path_rec_build() turns the recording into a path the
 * tracker can follow right away, with no map and no reflash: the car replays
 * what it drove, in the same odometry that measured it.
 */
#ifndef PATH_REC_H
#define PATH_REC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "golden_path.h"

#define PATH_REC_MAX     512U    /* 10 m at the 2 cm step; lap 1 is about 3 m */
#define PATH_REC_STEP_CM 2.0f

void path_rec_start(void);       /* forget the recording, not the last built path */
void path_rec_stop(void);
bool path_rec_active(void);
void path_rec_feed(float x_cm, float y_cm);
uint16_t path_rec_count(void);
const path_pt_t *path_rec_points(void);

/* Smooth and resample the recording. NULL on success, else why it was refused;
 * a refused recording leaves the previous path in place. */
const char *path_rec_build(void);
const path_t *path_rec_path(void);   /* NULL until a path was built or loaded */

/* Flash image of the built path: path_rec_path()->pts, n points and this CRC. */
uint32_t path_rec_crc(const path_pt_t *pts, uint16_t n);
bool path_rec_load(const path_pt_t *pts, uint16_t n, uint32_t crc);
void path_rec_clear(void);

#endif
