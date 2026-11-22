#include "drv8833.h"

#include "bsp.h"
#include "robot_config.h"

void drv8833_init(void)
{
    drv8833_coast();
    drv8833_enable(false);
}

void drv8833_enable(bool on) { bsp_motor_sleep(on); }

/* Slow decay (drive/brake) keeps speed close to linear in duty: one input is
 * held high and the other carries the inverted PWM. */
static void channel(float duty, uint16_t *in_a, uint16_t *in_b)
{
    if (duty > 1.0f) {
        duty = 1.0f;
    } else if (duty < -1.0f) {
        duty = -1.0f;
    }
    uint16_t off = (uint16_t)((1.0f - (duty < 0.0f ? -duty : duty)) * (float)BSP_PWM_MAX);
    if (duty >= 0.0f) {
        *in_a = BSP_PWM_MAX;
        *in_b = off;
    } else {
        *in_a = off;
        *in_b = BSP_PWM_MAX;
    }
}

void drv8833_set(float left, float right)
{
    uint16_t in1, in2, in3, in4;
    channel(right * (float)MOTOR_LEFT_SIGN, &in1, &in2);   /* channels crossed, see robot_config.h */
    channel(left * (float)MOTOR_RIGHT_SIGN, &in3, &in4);
    bsp_pwm_set(in1, in2, in3, in4);
}

void drv8833_brake(void) { bsp_pwm_set(BSP_PWM_MAX, BSP_PWM_MAX, BSP_PWM_MAX, BSP_PWM_MAX); }
void drv8833_coast(void) { bsp_pwm_set(0, 0, 0, 0); }
