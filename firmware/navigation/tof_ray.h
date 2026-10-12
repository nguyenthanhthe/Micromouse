/* Geometry of one ToF sample: where the beam of a sensor ended. */
#ifndef TOF_RAY_H
#define TOF_RAY_H

#include <stdbool.h>
#include <stdint.h>

#include "odometry.h"

/* True when one of the static cubes of the map accounts for this return. */
bool tof_ray_hits_static(const pose_t *pose, uint8_t sensor, uint16_t range_mm);

/* Position (cm, same frame as the pose) of the surface a ToF sample hit - used for Run-1 mapping. */
void tof_ray_hit(const pose_t *pose, uint8_t sensor, uint16_t range_mm, float *x_cm, float *y_cm);

#endif
