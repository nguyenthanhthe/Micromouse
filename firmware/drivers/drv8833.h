/* DRV8833 dual H-bridge on TIM2 CH1..4 (IN1..IN4) with nSLEEP on PA5. */
#ifndef DRV8833_H
#define DRV8833_H

#include <stdbool.h>

void drv8833_init(void);              /* asleep, outputs coasting */
void drv8833_enable(bool on);         /* nSLEEP */
void drv8833_set(float left, float right);   /* duty -1..+1, slow-decay drive */
void drv8833_brake(void);             /* both windings shorted; ISR safe */
void drv8833_coast(void);

#endif
