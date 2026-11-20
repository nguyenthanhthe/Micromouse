/* Main-loop sensor servicing: everything on the I2C bus plus the battery. */
#ifndef SENSOR_HUB_H
#define SENSOR_HUB_H

#include <stdbool.h>
#include <stdint.h>

#include "robot_config.h"

typedef void (*tof_sample_fn)(uint8_t sensor, uint16_t range_mm);

void sensor_hub_init(void);                 /* XSHUT sequencing, IMU bring-up */
void sensor_hub_poll(void);                 /* call as often as possible */
void sensor_hub_on_tof_sample(tof_sample_fn fn);

/* true: robot is known to be at rest -> learn the gyro bias, hold the heading.
 * false: integrate the gyro into the odometry heading. */
void sensor_hub_set_stationary(bool stationary);

bool     sensor_hub_imu_ok(void);
bool     sensor_hub_gyro_ready(void);
float    sensor_hub_gyro_z(void);            /* latest yaw rate, rad/s (0 when stale) */
uint8_t  sensor_hub_tof_present_mask(void);
uint32_t sensor_hub_tof_samples(void);       /* fresh ToF samples since boot, all sensors */
const uint16_t *sensor_hub_tof_ranges(void); /* TOF_COUNT entries, 0xFFFF = none */
float    sensor_hub_vbat(void);
float    sensor_hub_vbat_fast(void);         /* fast EMA (~57 ms tau) for brownout cutoff */
bool     sensor_hub_pack_present(void);      /* latched once battery > 5 V is seen */
bool     sensor_hub_picked_up(void);         /* tilted past PICKUP_TILT_G */
bool     sensor_hub_tilt_deg(float *pitch_deg, float *roll_deg);   /* false: IMU missing/stale */

#endif
