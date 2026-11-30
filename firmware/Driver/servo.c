#include "servo.h"

/* ============================================================
 * PWM 时基:72MHz / (PSC+1=72) / (ARR+1=20000) = 50Hz
 * 计数频率 1MHz → CCR 值即脉宽 µs(SG90:0.5ms~2.5ms ↔ 0°~180°)
 * 两端点顶死时收窄此区间,如 600/2400
 * ============================================================ */
#define SERVO_PULSE_MIN 500    /* 0° 脉宽 µs */
#define SERVO_PULSE_MAX 2500   /* 180° 脉宽 µs */

static uint8_t s_deg = WINDOW_ANGLE_CLOSED;   /* 当前角度(镜像) */
static volatile uint8_t s_enabled = 0; /* main + SysTick stop path */

void servo_init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef t;
    TIM_OCInitTypeDef oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM3, ENABLE);

    /* 上电先输出低电平;收到角度指令前不产生舵机控制脉冲。 */
    GPIO_ResetBits(GPIOA, GPIO_Pin_6);
    gpio.GPIO_Pin   = GPIO_Pin_6;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);

    /* TIM3 时基:72MHz / 72 = 1MHz(1µs/tick),20000 计数 = 20ms = 50Hz */
    TIM_TimeBaseStructInit(&t);
    t.TIM_Prescaler   = 71;
    t.TIM_Period      = 20000 - 1;
    t.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM3, &t);

    /* 配置 PWM,但默认关闭通道和定时器,不执行上电归位。 */
    TIM_OCStructInit(&oc);
    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Disable;
    oc.TIM_Pulse       = 0;
    TIM_OC1Init(TIM3, &oc);
    TIM_OC1PreloadConfig(TIM3, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM3, ENABLE);

    TIM_Cmd(TIM3, DISABLE);
    s_deg = WINDOW_ANGLE_CLOSED; /* 仅逻辑初态,未测量实际机械位置 */
    s_enabled = 0;
}

void servo_set_angle(uint8_t deg)
{
    if (deg > SERVO_ANGLE_MAX) deg = SERVO_ANGLE_MAX;
    s_deg = deg;
    servo_pulse_us((uint16_t)(SERVO_PULSE_MIN +
                   (uint32_t)deg * (SERVO_PULSE_MAX - SERVO_PULSE_MIN) / SERVO_ANGLE_MAX));
}

void servo_pulse_us(uint16_t pulse_us)
{
    GPIO_InitTypeDef gpio;
    if (pulse_us < SERVO_PULSE_MIN) pulse_us = SERVO_PULSE_MIN;
    if (pulse_us > SERVO_PULSE_MAX) pulse_us = SERVO_PULSE_MAX;
    /* 首次命令先装入有效脉宽,再把 PA6 交给定时器并开启输出。
     * 禁止先启用通道再等待预装载更新,避免短暂输出错误脉宽。 */
    TIM_Cmd(TIM3, DISABLE);
    TIM_CCxCmd(TIM3, TIM_Channel_1, TIM_CCx_Disable);
    TIM3->CCR1 = pulse_us;
    TIM_GenerateEvent(TIM3, TIM_EventSource_Update);
    TIM_SetCounter(TIM3, 0);
    gpio.GPIO_Pin = GPIO_Pin_6;
    gpio.GPIO_Mode = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);
    TIM_CCxCmd(TIM3, TIM_Channel_1, TIM_CCx_Enable);
    TIM_Cmd(TIM3, ENABLE);
    s_enabled = 1;
}

void servo_disable(void)
{
    GPIO_InitTypeDef gpio;
    TIM_CCxCmd(TIM3, TIM_Channel_1, TIM_CCx_Disable);
    TIM_Cmd(TIM3, DISABLE);
    GPIO_ResetBits(GPIOA, GPIO_Pin_6);
    gpio.GPIO_Pin = GPIO_Pin_6;
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);
    s_enabled = 0;
}

uint8_t servo_enabled(void)
{
    return s_enabled;
}

uint8_t servo_angle(void)
{
    return s_deg;
}
