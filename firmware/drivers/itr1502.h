/* Two downward ITR1502SR40A SMD reflective optical sensors (ADC1 IN8 left, IN9 right).
 * Optimal ground clearance: 4.0 mm (range: 1.0 .. 6.0 mm).
 * Emitter IR LEDs powered via PA8 (LINE_LED_EN -> Q2 N-MOSFET).
 */
#ifndef ITR1502_H
#define ITR1502_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { LINE_LEFT = 0, LINE_RIGHT = 1 } line_side_t;

void     itr1502_init(void);
uint16_t itr1502_raw(line_side_t side);
bool     itr1502_on_tape(line_side_t side);   /* one sample against the threshold */
uint16_t itr1502_threshold(void);
void     itr1502_set_threshold(uint16_t thr); /* clamped [100..4000], updates ADC watchdog window */

/* Moving-average floor calibration during the pre-start phase. Call
 * feed() regularly over the white floor; commit() locks the threshold.
 * Returns false when the spread between left and right is suspiciously
 * wide (check the sensor polarity). */
void itr1502_calibration_reset(void);
void itr1502_calibration_feed(void);
bool itr1502_calibration_commit(void);

/* Contrast capture for the on-site calibration: while the car is slid over
 * the white floor and over the black tape, the darkest and the brightest
 * reading of each sensor are recorded. commit() turns that span into the
 * threshold and applies it to the ADC watchdog.
 * Returns false when the capture saw too little contrast - the sensor is
 * too high, too low or the car never crossed the tape. */
void itr1502_capture_reset(void);
void itr1502_capture_feed(void);
bool itr1502_capture_commit(void);

/* Arm/disarm the ADC watchdog interrupt on the tape threshold. */
void itr1502_irq_arm(bool on);

/* Backward compatibility aliases for TCRT5000 naming */
#define tcrt5000_init                itr1502_init
#define tcrt5000_raw                 itr1502_raw
#define tcrt5000_on_tape             itr1502_on_tape
#define tcrt5000_threshold           itr1502_threshold
#define tcrt5000_calibration_reset   itr1502_calibration_reset
#define tcrt5000_calibration_feed    itr1502_calibration_feed
#define tcrt5000_calibration_commit  itr1502_calibration_commit
#define tcrt5000_irq_arm             itr1502_irq_arm

#endif /* ITR1502_H */
