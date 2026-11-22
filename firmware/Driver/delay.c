#include "delay.h"

/* ============================================================
 * delay_init —— 使能内核 DWT 周期计数器
 *
 * 为什么改用 DWT:定时器(TIM2)已分配给风扇 PWM(v0.7),
 * 延时改用 Cortex-M3 内核自带的调试计数器,零外设占用、零引脚冲突。
 * 植保项目同款方案,实跑验证过。
 *
 * 原理:DWT->CYCCNT 每 CPU 周期 +1(72MHz),无符号减法做差值,
 * 计数器约 59.6 秒回绕一次,回绕不影响结果(天然回绕安全)。
 * ============================================================ */
void delay_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;   /* 打开调试组件(否则 DWT 不可用) */
    DWT->CYCCNT    = 0;                               /* 计数器清零 */
    DWT->CTRL     |= DWT_CTRL_CYCCNTENA_Msk;          /* 计数器开跑:每 CPU 周期 +1 */
}

/* 阻塞式 µs 延时
 * - 实际延时 ≥ 目标(调用开销计入,只偏长不偏短;被中断打断会再拉长)
 * - 上限:us ≤ 2^32 / 72 ≈ 59.6 秒(32 位运算限制) */
void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000);   /* 72MHz:1µs = 72 cycle */

    while ((DWT->CYCCNT - start) < ticks) { }
}

/* ms 延时:拆成 1ms 一段循环(与 TIM2 版行为一致) */
void delay_ms(uint32_t ms)
{
    while (ms--) {
        delay_us(1000);
    }
}
