#include "stepper.h"

/* ============================================================
 * 半步八拍表(低 4 位 = IN1~IN4,1=该相通电)
 * A(0x1)→AB(0x3)→B(0x2)→BC(0x6)→C(0x4)→CD(0xC)→D(0x8)→DA(0x9)
 * 开帘索引递增,关帘索引递减(倒序走拍)
 * ============================================================ */
static const uint8_t s_seq[8] = { 0x1, 0x3, 0x2, 0x6, 0x4, 0xC, 0x8, 0x9 };

#define STEPPER_CREDIT_PER_STEP 200U /* 100%: two 1ms ticks per half-step */
#define STEPS_PER_REV         4096                           /* 半步拍数/输出圈 */
#define STEPPER_TRAVEL_STEPS  (STEPS_PER_REV * STEPPER_TRAVEL_REV)

/* Main commands + SysTick steps: short critical sections protect updates. */
static volatile uint8_t s_mode = STEPPER_STOPPED;
static volatile uint16_t s_pos = 0;
static volatile uint8_t s_idx = 0;
static volatile uint32_t s_last_ms = 0;
static volatile uint16_t s_credit = 0;
static volatile uint8_t s_speed = STEPPER_SPEED_DEFAULT;

extern volatile uint32_t g_sys_ms;              /* main.c SysTick 1ms 节拍 */

/* 一次写 BSRR 原子刷新四相:低 16 位置 1(通电),高 16 位清零(断电) */
static void stepper_phases(uint8_t bits)
{
    uint32_t set = 0, clr = 0;

    if (bits & 0x1) set |= GPIO_Pin_12; else clr |= GPIO_Pin_12;   /* IN1 相A */
    if (bits & 0x2) set |= GPIO_Pin_13; else clr |= GPIO_Pin_13;   /* IN2 相B */
    if (bits & 0x4) set |= GPIO_Pin_14; else clr |= GPIO_Pin_14;   /* IN3 相C */
    if (bits & 0x8) set |= GPIO_Pin_15; else clr |= GPIO_Pin_15;   /* IN4 相D */
    GPIOB->BSRR = clr << 16 | set;
}

void stepper_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE);   /* 与 led/dht11 同端口 */

    gpio.GPIO_Pin   = GPIO_Pin_12 | GPIO_Pin_13 | GPIO_Pin_14 | GPIO_Pin_15;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOB, &gpio);

    s_mode = STEPPER_STOPPED;
    s_pos  = 0;
    s_idx  = 0;
    s_last_ms = 0;
    s_credit = 0;
    s_speed = STEPPER_SPEED_DEFAULT;
    stepper_phases(0);      /* 上电断相,发热为零 */
}

/* open/close 只改行进方向,由 tick 到拍走;stop 立即断相 */
void stepper_cmd(stepper_state_e s)
{
    uint32_t mask = __get_PRIMASK();
    __disable_irq();
    if ((s != STEPPER_OPEN && s != STEPPER_CLOSE)
        || (s == STEPPER_OPEN && s_pos >= STEPPER_TRAVEL_STEPS)
        || (s == STEPPER_CLOSE && s_pos == 0)) s = STEPPER_STOPPED;
    if (s_mode != (uint8_t)s) {
        s_last_ms = g_sys_ms;
        s_credit = 0;
    }
    s_mode = (uint8_t)s;
    if (s == STEPPER_STOPPED) {
        stepper_phases(0);
    }
    __set_PRIMASK(mask);
}

uint8_t stepper_set_speed(uint32_t pct)
{
    uint32_t mask;
    if (pct < STEPPER_SPEED_MIN || pct > STEPPER_SPEED_MAX) return 1;
    mask = __get_PRIMASK();
    __disable_irq();
    s_speed = (uint8_t)pct;
    s_credit = 0;
    s_last_ms = g_sys_ms;
    __set_PRIMASK(mask);
    return 0;
}

uint8_t stepper_speed_pct(void) { return s_speed; }

void stepper_tick(void)
{
    uint32_t now = g_sys_ms;
    if (s_mode == STEPPER_STOPPED) {
        return;
    }
    if (now == s_last_ms) return;
    /* Accumulate one tick only. After missed ticks, never burst/catch up steps.
     * Fractional pacing: e.g. 30% alternates 6/7ms rather than rounding to 7. */
    s_last_ms = now;
    s_credit = (uint16_t)(s_credit + s_speed);
    if (s_credit < STEPPER_CREDIT_PER_STEP) return;
    s_credit = (uint16_t)(s_credit - STEPPER_CREDIT_PER_STEP);
    if ((s_mode == STEPPER_OPEN  && s_pos >= STEPPER_TRAVEL_STEPS) ||
        (s_mode == STEPPER_CLOSE && s_pos == 0)) {
        s_mode = STEPPER_STOPPED;       /* 到行程:断相保持,等待新指令 */
        stepper_phases(0);
        return;
    }
    if (s_mode == STEPPER_OPEN) {
        s_idx = (uint8_t)((s_idx + 1) & 7);
        s_pos++;
    } else {
        s_idx = (uint8_t)((s_idx + 7) & 7);     /* 倒序一拍(-1 mod 8) */
        s_pos--;
    }
    stepper_phases(s_seq[s_idx]);
}

uint8_t stepper_busy(void)
{
    return (s_mode != STEPPER_STOPPED);
}

uint8_t stepper_pos_pct(void)
{
    return (uint8_t)((uint32_t)s_pos * 100 / STEPPER_TRAVEL_STEPS);
}
