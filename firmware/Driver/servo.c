#include "servo.h"

/* ============================================================
 * PWM 时基:72MHz / (PSC+1=72) / (ARR+1=20000) = 50Hz
 * 计数频率 1MHz → CCR 值即脉宽 µs(SG90:0.5ms~2.5ms ↔ 0°~180°)
 * 两端点顶死时收窄此区间,如 600/2400
 * ============================================================ */
#define SERVO_TIM       TIM3
#define SERVO_PULSE_MIN 500u    /* 0° 脉宽 µs */
#define SERVO_PULSE_MAX 2500u   /* 180° 脉宽 µs */

static uint8_t s_deg = WINDOW_ANGLE_CLOSED;   /* 当前角度(镜像) */

void servo_init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef t;
    TIM_OCInitTypeDef oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    /* PA6 = TIM3_CH1:复用推挽(引脚控制权交给定时器) */
    gpio.GPIO_Pin   = GPIO_Pin_6;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);

    /* TIM3 时基:72MHz / 72 = 1MHz(1µs/tick),20000 计数 = 20ms = 50Hz */
    TIM_TimeBaseStructInit(&t);
    t.TIM_Prescaler   = 71;
    t.TIM_Period      = 20000u - 1;
    t.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &t);

    /* CH1 PWM 模式 1:CNT < CCR 输出高;上电即到关窗位,避免上电悬空乱转 */
    TIM_OCStructInit(&oc);
    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_Pulse       = SERVO_PULSE_MIN;
    TIM_OC1Init(TIM3, &oc);
    TIM_OC1PreloadConfig(TIM3, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM3, ENABLE);

    TIM_Cmd(TIM3, ENABLE);

    /* 上电即到关窗位:统一走 set_angle,保证 CCR 与角度镜像一致
     * (不硬编码 0° 脉宽,标定改 WINDOW_ANGLE_CLOSED 后依然自洽) */
    servo_set_angle(WINDOW_ANGLE_CLOSED);
}

void servo_set_angle(uint8_t deg)
{
    if (deg > SERVO_ANGLE_MAX) deg = SERVO_ANGLE_MAX;
    s_deg = deg;
    /* 线性插值 0~180° → 500~2500µs;180*2000 超 uint16,乘法走 32 位 */
    SERVO_TIM->CCR1 = (uint16_t)(SERVO_PULSE_MIN +
                      (uint32_t)deg * (SERVO_PULSE_MAX - SERVO_PULSE_MIN) / SERVO_ANGLE_MAX);
}

uint8_t servo_angle(void)
{
    return s_deg;
}
