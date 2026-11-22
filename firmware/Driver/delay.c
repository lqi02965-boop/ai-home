#include "delay.h"

/* ============================================================
 * delay_init —— 把 TIM2 配成"1µs 一格、自由向上跑的秒表"
 *
 * 时钟链路(F1 特色):
 *   SYSCLK 72MHz → AHB 不分频 72MHz → APB1 ÷2 = 36MHz
 *   → 挂在 APB1 上的定时器时钟 ×2 = 72MHz(APB 分频≠1 时定时器时钟翻倍)
 *   → 预分频 ÷(PSC+1) = ÷72 → 计数频率 1MHz,即 1 tick = 1µs
 *
 * 无中断:轮询法延时,CPU 空转读 CNT,不配 NVIC/不使能中断
 * (中断法:时基 + NVIC + TIM_ITConfig + ISR,M3 主循环忙再考虑)
 * 原理详解见知识库:D:\knowledge\单片机基础\delay.md
 * ============================================================ */
void delay_init(void)
{
    TIM_TimeBaseInitTypeDef t;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    TIM_TimeBaseStructInit(&t);
    t.TIM_Prescaler         = 72 - 1;      /* PSC 写 71:分频系数 = PSC+1 = 72(RM0008: CK_CNT = f/(PSC+1)) */
    t.TIM_Period            = 0xFFFF;      /* ARR 顶格:回绕点推到最远。delay_us(uint16_t) 参数上限 65535,
                                              ARR < 参数会造成 CNT 回绕追不上目标 → 死循环,故唯一安全值 */
    t.TIM_CounterMode       = TIM_CounterMode_Up;  /* 向上:CNT 值即已走时间,比较最直观;
                                                      另有 Down / CenterAligned1~3(对称 PWM 用) */
    t.TIM_ClockDivision     = TIM_CKD_DIV1;        /* 只影响数字滤波采样节拍,不改计数频率 */
    t.TIM_RepetitionCounter = 0;                   /* 仅 TIM1/TIM8 高级定时器有效,TIM2 无视 */
    TIM_TimeBaseInit(TIM2, &t);

    TIM_Cmd(TIM2, ENABLE);                         /* CR1.CEN = 1,开始计数 */
}

/* 阻塞式 µs 延时:清零 CNT 后轮询到目标
 * - 精度:实际延时 ≥ 目标(调用开销计入,只偏长不偏短;被中断打断会再拉长)
 * - 单次上限 65535µs(参数 uint16_t + ARR 顶格的共同约束) */
void delay_us(uint16_t us)
{
    TIM_SetCounter(TIM2, 0);
    while (TIM_GetCounter(TIM2) < us) { }
}

/* ms 延时:拆成 1ms 一段循环
 * 为什么不一次 delay_us(大值):uint16_t 上限 65535µs;分段且每段归零,误差不跨段累积
 * 没有 delay_s:秒级 = delay_ms(1000);非阻塞秒级定时属 M3 软件定时器/中断范畴 */
void delay_ms(uint32_t ms)
{
    while (ms--) {
        delay_us(1000);
    }
}
