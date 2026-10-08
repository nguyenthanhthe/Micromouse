/* Decide which of the 3 candidate spots in each box holds the random cube.
 *
 * Every ToF sample is a cone from a known pose. For each candidate spot inside
 * the cone: a return at the spot's distance is a vote for it; if the spot is
 * squarely in the beam and the return comes from well behind it (or there is
 * none), that is a vote against it. Returns explained by a static cube are
 * ignored.
 */
#ifndef TOF_VOTING_H
#define TOF_VOTING_H

#include <stdbool.h>
#include <stdint.h>

#include "odometry.h"

typedef enum { BOX_A = 0, BOX_B = 1, BOX_COUNT } box_t;

void tof_voting_reset(void);
/* range_mm = 0xFFFF when the sensor reported no target. */
void tof_voting_feed(const pose_t *pose, uint8_t sensor, uint16_t range_mm);

bool    tof_voting_decided(box_t box);
uint8_t tof_voting_spot(box_t box);                       /* valid once decided */
/* Out of time: lock in the most plausible spot (fallback if there is no evidence). */
uint8_t tof_voting_force(box_t box, uint8_t fallback);
void    tof_voting_counts(box_t box, uint16_t hits[3], uint16_t misses[3]);

/* World position (cm) of the surface a ToF sample hit - used for Run-1 mapping. */
void    tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm);

#endif
