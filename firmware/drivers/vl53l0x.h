/* VL53L0X time-of-flight ranger (register-level driver, continuous mode). */
#ifndef VL53L0X_H
#define VL53L0X_H

#include <stdbool.h>
#include <stdint.h>

#define VL53L0X_DEFAULT_ADDR 0x29U
#define VL53L0X_OUT_OF_RANGE 0xFFFFU

typedef struct {
    uint8_t addr;            /* 7-bit */
    uint8_t stop_variable;
    bool    present;
} vl53l0x_t;

/* Bring up one sensor that has just been released from XSHUT (so it answers
 * at 0x29), move it to new_addr and start back-to-back ranging. */
bool vl53l0x_init(vl53l0x_t *dev, uint8_t new_addr, uint32_t timing_budget_us);

/* Non-blocking: true when a new measurement was read. *range_mm is
 * VL53L0X_OUT_OF_RANGE when the sensor saw no target. */
bool vl53l0x_poll(vl53l0x_t *dev, uint16_t *range_mm);

#endif
