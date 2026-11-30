#include "window_motion.h"
#include "servo.h"

/* SysTick owns timeouts, main owns commands. Main mutations use short
 * interrupt-masked sections; never hold interrupts across a delay. */
static volatile window_motion_e s_motion = WINDOW_STOPPED;
static volatile window_position_e s_position = WINDOW_POSITION_UNKNOWN;
static volatile window_position_e s_after_stop = WINDOW_POSITION_UNKNOWN;
static volatile uint32_t s_started, s_run_ms;
static volatile uint32_t s_open_ms = WINDOW_OPEN_DEFAULT_MS;
static volatile uint32_t s_close_ms = WINDOW_CLOSE_DEFAULT_MS;

void window_motion_init(void)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    s_motion = WINDOW_STOPPED;
    s_position = s_after_stop = WINDOW_POSITION_UNKNOWN;
    s_started = 0;
    s_open_ms = WINDOW_OPEN_DEFAULT_MS;
    s_close_ms = WINDOW_CLOSE_DEFAULT_MS;
    servo_disable();
    __set_PRIMASK(mask);
}

uint8_t window_motion_start(uint8_t opening, uint32_t now)
{
    uint8_t result = 0;
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if (s_motion != WINDOW_STOPPED) result = 1;
    else if ((opening && s_position != WINDOW_POSITION_CLOSED)
          || (!opening && s_position != WINDOW_POSITION_OPEN)) result = 2;
    else {
        s_started = now;
        s_run_ms = opening ? s_open_ms : s_close_ms;
        s_motion = opening ? WINDOW_OPENING : WINDOW_CLOSING;
        s_position = s_after_stop = WINDOW_POSITION_UNKNOWN;
        servo_pulse_us(opening ? WINDOW_OPEN_US : WINDOW_CLOSE_US);
    }
    __set_PRIMASK(mask);
    return result;
}

static void begin_stop(uint32_t now, window_position_e target)
{
    servo_pulse_us(WINDOW_STOP_US);
    s_motion = WINDOW_STOPPING;
    s_after_stop = target;
    s_started = now;
}

void window_motion_stop(uint32_t now)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if (s_motion != WINDOW_STOPPED) {
        s_position = s_after_stop = WINDOW_POSITION_UNKNOWN;
        if (s_motion != WINDOW_STOPPING) begin_stop(now, WINDOW_POSITION_UNKNOWN);
    } else if (servo_enabled()) {
        s_position = WINDOW_POSITION_UNKNOWN;
        begin_stop(now, WINDOW_POSITION_UNKNOWN);
    }
    __set_PRIMASK(mask);
}

void window_motion_tick(uint32_t now)
{
    uint32_t elapsed = now - s_started; /* called every 1ms from SysTick */
    if ((s_motion == WINDOW_OPENING || s_motion == WINDOW_CLOSING)
        && elapsed >= s_run_ms) {
        window_position_e target = s_motion == WINDOW_OPENING
                                 ? WINDOW_POSITION_OPEN : WINDOW_POSITION_CLOSED;
        if (elapsed - s_run_ms > 5U) target = WINDOW_POSITION_UNKNOWN;
        begin_stop(now, target);
    } else if (s_motion == WINDOW_STOPPING && elapsed >= WINDOW_STOP_HOLD_MS) {
        servo_disable();
        s_position = s_after_stop;
        s_motion = WINDOW_STOPPED;
    }
}

window_motion_e window_motion_state(void)
{
    return s_motion;
}

uint32_t window_motion_remaining(uint32_t now)
{
    uint32_t limit, elapsed, mask = __get_PRIMASK();
    __disable_irq();
    if (s_motion == WINDOW_STOPPED) { __set_PRIMASK(mask); return 0; }
    limit = s_motion == WINDOW_STOPPING ? WINDOW_STOP_HOLD_MS : s_run_ms;
    elapsed = now - s_started;
    __set_PRIMASK(mask);
    return elapsed < limit ? limit - elapsed : 0;
}

window_position_e window_position(void) { return s_position; }
uint32_t window_open_ms(void) { return s_open_ms; }
uint32_t window_close_ms(void) { return s_close_ms; }

uint8_t window_confirm_closed(void)
{
    uint8_t result = 0;
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if (s_motion != WINDOW_STOPPED) result = 1;
    else s_position = WINDOW_POSITION_CLOSED;
    __set_PRIMASK(mask);
    return result;
}

uint8_t window_configure_times(uint32_t open_ms, uint32_t close_ms)
{
    uint8_t result = 0;
    uint32_t mask;
    if (open_ms < WINDOW_MIN_RUN_MS || open_ms > WINDOW_MAX_RUN_MS
        || close_ms < WINDOW_MIN_RUN_MS || close_ms > WINDOW_MAX_RUN_MS) return 2;
    mask = __get_PRIMASK();
    __disable_irq();
    if (s_motion != WINDOW_STOPPED) result = 1;
    else { s_open_ms = open_ms; s_close_ms = close_ms; }
    __set_PRIMASK(mask);
    return result;
}
