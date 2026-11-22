#include "delay.h"

/* TIM2 定时器延时:定时器时钟 72MHz(APB1 36MHz ×2),预分频 72 → 计数频率 1MHz */
void delay_init(void)
{
    TIM_TimeBaseInitTypeDef t;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    TIM_TimeBaseStructInit(&t);
    t.TIM_Prescaler         = 72 - 1;          /* 72MHz / 72 = 1MHz */
    t.TIM_Period            = 0xFFFF;          /* 16 位向上计数,自由跑 */
    t.TIM_CounterMode       = TIM_CounterMode_Up;
    t.TIM_ClockDivision     = TIM_CKD_DIV1;
    t.TIM_RepetitionCounter = 0;
    TIM_TimeBaseInit(TIM2, &t);

    TIM_Cmd(TIM2, ENABLE);
}

/* 阻塞式 µs 延时:清零计数器后轮询,单次 ≤ 65535µs */
void delay_us(uint16_t us)
{
    TIM_SetCounter(TIM2, 0);
    while (TIM_GetCounter(TIM2) < us) { }
}

void delay_ms(uint32_t ms)
{
    while (ms--) {
        delay_us(1000);
    }
}
