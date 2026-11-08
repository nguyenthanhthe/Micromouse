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
#define PATH_REC_TOF_NONE 255U   /* 2 mm units in path_rec_image_t.tof; nothing near enough to use */

/* What survives a power loss: the built path and what the ToF sensors read at
 * each of its points. */
#define PATH_REC_TOF_FRONT_L 2U
#define PATH_REC_TOF_FRONT_R 3U
typedef struct {
    path_pt_t pts[PATH_REC_MAX];
    uint8_t   tof[4][PATH_REC_MAX];  /* left diagonal, right diagonal, front left, front right */
} path_rec_image_t;

void path_rec_start(void);       /* forget the recording, not the last built path */
void path_rec_stop(void);
bool path_rec_active(void);
/* Kept with the next point fed. */
void path_rec_set_tof(uint16_t left_mm, uint16_t right_mm, uint16_t front_l_mm, uint16_t front_r_mm);
void path_rec_feed(float x_cm, float y_cm);
uint16_t path_rec_count(void);
const path_pt_t *path_rec_points(void);

/* Smooth and resample the recording. NULL on success, else why it was refused;
 * a refused recording leaves the previous path in place. */
const char *path_rec_build(void);
const path_t *path_rec_path(void);   /* NULL until a path was built or loaded */

const path_rec_image_t *path_rec_image(void);
uint32_t path_rec_crc(const path_rec_image_t *img);
bool path_rec_load(const path_rec_image_t *img, uint16_t n, uint32_t crc);
void path_rec_clear(void);

/* Replay, one diagonal sample at arc length s: how far (cm, + = left) to shift
 * the odometry so that it agrees with what this sensor read here when the path
 * was driven. 0 when the taught and live readings can not be trusted. */
float path_rec_tof_fix(uint8_t side, float s_cm, uint16_t range_mm);

/* Replay, one front sample (PATH_REC_TOF_FRONT_L/R) at arc length s: how far
 * (cm, + = forward) to shift the odometry along the car. Only where the taught
 * reading closed on a face straight ahead; 0 otherwise. */
float path_rec_front_fix(uint8_t front, float s_cm, uint16_t range_mm);

/* Standing on the start, live readings in path_rec_image_t.tof order (left diag,
 * right diag, front left, front right): where the car stands against where the
 * path was taught, + = left / forward, cm. Returns which of the two it found. */
#define PATH_REC_START_LAT 1U
#define PATH_REC_START_FWD 2U
uint8_t path_rec_start_offset(const uint16_t live_mm[4], float *lat_cm, float *fwd_cm);

/* A front sensor reads this at arc length s: true when the taught run saw nothing
 * like it around here, so it is something new and not what the path passed by. */
bool path_rec_front_unexpected(uint8_t front, float s_cm, uint16_t range_mm);

/* Blocked straight ahead on the taught path at arc length s. Which way around:
 * +1 left, -1 right, 0 no room. A car that reads further from what it saw while
 * being taught has drifted the other way, so it goes back toward the path;
 * otherwise it takes the side with more room. */
int path_rec_detour_side(float s_cm, uint16_t left_mm, uint16_t right_mm);

/* Polyline around a hit at (hx, hy) for a car at (x, y, th): to the side of the
 * hit, past it, back onto the taught path. Writes PATH_REC_DETOUR_WP points in
 * mm and the arc length to resume from. false: no taught path left to join, or
 * the detour would stray further from the taught path than the fence allows. */
#define PATH_REC_DETOUR_WP 4U
bool path_rec_detour_line(float x, float y, float th, float hx, float hy, int side,
                          path_pt_t line[PATH_REC_DETOUR_WP], float *s_rejoin_cm);

#endif
