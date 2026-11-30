#include <assert.h>
#include <stdio.h>
#include "stepper.h"

uint32_t host_primask;
volatile uint32_t g_sys_ms;
GPIO_TypeDef host_gpio_b;
void RCC_APB2PeriphClockCmd(uint32_t peripheral, uint32_t state) { (void)peripheral; (void)state; }
void GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *gpio) { (void)port; (void)gpio; }

static unsigned ticks(unsigned count)
{
    unsigned steps = 0;
    while (count--) {
        uint32_t before = host_gpio_b.BSRR;
        g_sys_ms++;
        stepper_tick();
        if (host_gpio_b.BSRR != before && (host_gpio_b.BSRR & 0xf000U)) steps++;
    }
    return steps;
}

static unsigned finish(void)
{
    unsigned steps = 0, guard = 300000;
    while (stepper_busy() && guard--) steps += ticks(1);
    assert(!stepper_busy() && guard);
    assert((host_gpio_b.BSRR & 0xf000U) == 0);
    return steps;
}

int main(void)
{
    uint32_t before;
    stepper_init();
    assert(!stepper_busy() && stepper_pos_pct() == 0 && stepper_speed_pct() == 50);
    stepper_cmd(STEPPER_CLOSE);
    assert(!stepper_busy());
    before = host_gpio_b.BSRR;
    assert(stepper_set_speed(10) == 0 && !stepper_busy() && before == host_gpio_b.BSRR);
    assert(stepper_set_speed(0) == 1 && stepper_set_speed(9) == 1);
    assert(stepper_set_speed(101) == 1 && stepper_speed_pct() == 10);
    assert(stepper_set_speed(100) == 0);
    stepper_cmd(STEPPER_OPEN);
    assert(ticks(100) == 50);
    before = host_gpio_b.BSRR;
    assert(stepper_set_speed(50) == 0 && stepper_busy() && before == host_gpio_b.BSRR);
    assert(ticks(100) == 25);
    stepper_cmd(STEPPER_STOPPED);
    assert(ticks(100) == 0 && !stepper_busy());
    assert(stepper_set_speed(10) == 0);
    stepper_cmd(STEPPER_OPEN);
    assert(ticks(100) == 5);
    assert(stepper_set_speed(30) == 0);
    assert(ticks(100) == 15); /* fractional 6/7ms pacing */
    assert(stepper_set_speed(100) == 0);
    assert(finish() == 4096U * STEPPER_TRAVEL_REV - 95U);
    assert(stepper_pos_pct() == 100);
    stepper_cmd(STEPPER_OPEN);
    assert(!stepper_busy());
    stepper_cmd(STEPPER_CLOSE);
    assert(finish() == 4096U * STEPPER_TRAVEL_REV);
    assert(stepper_pos_pct() == 0);
    /* Millisecond wrap and missed ticks do not cause a burst of phases. */
    g_sys_ms = UINT32_MAX - 5U;
    stepper_cmd(STEPPER_OPEN);
    assert(ticks(20) == 10);
    before = host_gpio_b.BSRR;
    g_sys_ms += 1000;
    stepper_tick();
    assert(before == host_gpio_b.BSRR); /* one tick of credit, not 1000ms catch-up */
    assert(ticks(1) == 1);
    stepper_cmd(STEPPER_STOPPED);
    host_primask = 1;
    assert(stepper_set_speed(50) == 0 && host_primask == 1);
    stepper_cmd(STEPPER_OPEN);
    assert(host_primask == 1);
    stepper_cmd(STEPPER_STOPPED);
    assert(!stepper_busy());
    puts("stepper: speed, fractional pacing, live update, pause, endpoints, wrap OK");
    return 0;
}
