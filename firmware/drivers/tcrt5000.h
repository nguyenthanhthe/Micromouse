/* Two downward ITR1502SR40A SMD reflective sensors (ADC1 IN8 left, IN9 right). */
#ifndef TCRT5000_H
#define TCRT5000_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { LINE_LEFT = 0, LINE_RIGHT = 1 } line_side_t;

void     tcrt5000_init(void);
uint16_t tcrt5000_raw(line_side_t side);
bool     tcrt5000_on_tape(line_side_t side);   /* one sample against the threshold */
uint16_t tcrt5000_threshold(void);

/* Floor calibration: feed while both sensors sit on bare floor, then commit.
 * Commit returns false (and keeps the old threshold) when the floor reading
 * is implausible for the configured polarity. */
void tcrt5000_calibration_reset(void);
void tcrt5000_calibration_feed(void);
bool tcrt5000_calibration_commit(void);

/* Arm/disarm the ADC watchdog interrupt on the tape threshold. */
void tcrt5000_irq_arm(bool on);

/* Aliases for ITR1502SR40A naming */
#define itr1502_init                tcrt5000_init
#define itr1502_raw                 tcrt5000_raw
#define itr1502_on_tape             tcrt5000_on_tape
#define itr1502_threshold           tcrt5000_threshold
#define itr1502_calibration_reset   tcrt5000_calibration_reset
#define itr1502_calibration_feed    tcrt5000_calibration_feed
#define itr1502_calibration_commit  tcrt5000_calibration_commit
#define itr1502_irq_arm             tcrt5000_irq_arm

#endif
