#include <assert.h>
#include <stdio.h>
#include "window_motion.h"

static uint16_t pulse;
static uint8_t enabled;
static unsigned writes;
uint32_t host_primask;
void servo_pulse_us(uint16_t us) { pulse = us; enabled = 1; writes++; }
void servo_disable(void) { enabled = 0; }
uint8_t servo_enabled(void) { return enabled; }

int main(void)
{
    uint32_t start;
    window_motion_init();
    assert(!enabled && window_motion_state() == WINDOW_STOPPED && writes == 0);
    assert(window_position() == WINDOW_POSITION_UNKNOWN);
    assert(window_motion_start(1, 0) == 2 && window_motion_start(0, 0) == 2);
    assert(window_confirm_closed() == 0 && writes == 0);
    window_motion_stop(10); /* idle stop cannot introduce a pulse */
    assert(writes == 0);

    assert(window_motion_start(1, 100) == 0);
    assert(pulse == WINDOW_OPEN_US && window_motion_state() == WINDOW_OPENING);
    assert(window_motion_remaining(200) == 350);
    assert(window_motion_start(0, 200) == 1); /* no reverse or extension while busy */
    assert(window_confirm_closed() == 1);
    assert(window_configure_times(400, 450) == 1);
    assert(pulse == WINDOW_OPEN_US && writes == 1);
    window_motion_tick(549);
    assert(pulse == WINDOW_OPEN_US);
    window_motion_tick(550);
    assert(pulse == WINDOW_STOP_US && enabled && window_motion_state() == WINDOW_STOPPING);
    window_motion_tick(669);
    assert(enabled);
    window_motion_tick(670);
    assert(!enabled && window_motion_state() == WINDOW_STOPPED);
    assert(window_motion_remaining(670) == 0);
    assert(window_position() == WINDOW_POSITION_OPEN);
    {
        unsigned old_writes = writes;
        assert(window_motion_start(1, 800) == 2); /* repeated opening after completion */
        assert(writes == old_writes);
    }

    assert(window_motion_start(0, 1000) == 0);
    assert(pulse == WINDOW_CLOSE_US && window_motion_state() == WINDOW_CLOSING);
    window_motion_stop(1050); /* explicit early stop */
    assert(pulse == WINDOW_STOP_US);
    window_motion_tick(1170);
    assert(!enabled && window_motion_state() == WINDOW_STOPPED);
    assert(window_position() == WINDOW_POSITION_UNKNOWN);
    assert(window_motion_start(0, 1200) == 2 && window_motion_start(1, 1200) == 2);
    window_motion_tick(5000); /* later ticks cannot restart motion */
    assert(!enabled);

    assert(window_confirm_closed() == 0);
    assert(window_configure_times(99, 500) == 2);
    assert(window_configure_times(500, 1001) == 2);
    assert(window_configure_times(500, 480) == 0);
    assert(window_open_ms() == 500 && window_close_ms() == 480);

    start = UINT32_MAX - 250;
    assert(window_motion_start(1, start) == 0);
    assert(window_motion_remaining(start + 499U) == 1);
    window_motion_tick(start + 500U);
    assert(window_motion_state() == WINDOW_STOPPING);
    window_motion_tick(start + 620U);
    assert(window_motion_state() == WINDOW_STOPPED && !enabled);
    assert(window_position() == WINDOW_POSITION_OPEN);

    assert(window_motion_start(0, 6000) == 0);
    assert(window_motion_remaining(6100) == 380);
    window_motion_tick(6480);
    window_motion_tick(6600);
    assert(window_position() == WINDOW_POSITION_CLOSED);
    assert(window_motion_start(0, 6700) == 2);

    assert(window_motion_start(1, 7000) == 0);
    window_motion_tick(10000); /* lost/late tick: stop but do not claim an endpoint */
    assert(window_motion_state() == WINDOW_STOPPING && pulse == WINDOW_STOP_US);
    window_motion_tick(10120);
    assert(window_position() == WINDOW_POSITION_UNKNOWN);
    assert(!enabled);

    assert(window_confirm_closed() == 0);
    assert(window_motion_start(1, 11000) == 0);
    window_motion_tick(11500);
    window_motion_stop(11550); /* stop cancels endpoint estimate, no hold extension */
    window_motion_stop(11590);
    window_motion_tick(11620);
    assert(window_motion_state() == WINDOW_STOPPED && !enabled);
    assert(window_position() == WINDOW_POSITION_UNKNOWN);
    host_primask = 1;
    assert(window_confirm_closed() == 0 && host_primask == 1);
    host_primask = 0;
    window_motion_init();
    assert(window_position() == WINDOW_POSITION_UNKNOWN && host_primask == 0);
    assert(window_open_ms() == 450 && window_close_ms() == 500);
    puts("window_motion: alternation, unknown position, calibration, stop, wrap, delayed tick OK");
    return 0;
}
