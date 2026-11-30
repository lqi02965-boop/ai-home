#ifndef WINDOW_MOTION_H
#define WINDOW_MOTION_H

#include <stdint.h>

/* User confirmed a 360-degree continuous-rotation servo, not a position servo.
 * Start with unloaded short tests. Swap OPEN/CLOSE pulses if direction is wrong.
 * STOP_US is a nominal neutral point, not a measured/calibrated stop value.
 */
#define WINDOW_OPEN_US       1300U
#define WINDOW_CLOSE_US      1700U
#define WINDOW_STOP_US       1500U
#define WINDOW_OPEN_DEFAULT_MS  450U /* initial trial: user reports opening overshoot */
#define WINDOW_CLOSE_DEFAULT_MS 500U
#define WINDOW_MIN_RUN_MS       100U
#define WINDOW_MAX_RUN_MS       1000U
#define WINDOW_STOP_HOLD_MS  120U

typedef enum {
    WINDOW_STOPPED = 0,
    WINDOW_OPENING = 1,
    WINDOW_CLOSING = 2,
    WINDOW_STOPPING = 3
} window_motion_e;

/* Estimates from completed timed actions, NOT measured endpoints. */
typedef enum {
    WINDOW_POSITION_UNKNOWN = 0,
    WINDOW_POSITION_CLOSED = 1,
    WINDOW_POSITION_OPEN = 2
} window_position_e;

void window_motion_init(void);
uint8_t window_motion_start(uint8_t opening, uint32_t now); /* 1=busy,2=position forbids */
void window_motion_stop(uint32_t now);
void window_motion_tick(uint32_t now);
window_motion_e window_motion_state(void);
uint32_t window_motion_remaining(uint32_t now);
window_position_e window_position(void);
uint8_t window_confirm_closed(void); /* operator establishes reference; no motion */
uint8_t window_configure_times(uint32_t open_ms, uint32_t close_ms); /* 1=busy,2=invalid */
uint32_t window_open_ms(void);
uint32_t window_close_ms(void);

#endif
