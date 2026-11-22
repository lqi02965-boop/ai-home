#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

/* 阻塞式延时:内核 DWT 周期计数器(Cortex-M3 自带,零外设/零引脚占用)
 * v0.7:原 TIM2 秒表已让位给风扇 PWM(TIM2_CH1),延时改用 DWT
 * 实现:轮询法,无中断,阻塞精确;实际延时 ≥ 目标(只偏长不偏短)
 * 原理详解:D:\knowledge\单片机基础\delay.md */
void delay_init(void);
void delay_us(uint32_t us);       /* 上限约 59.6 秒 */
void delay_ms(uint32_t ms);       /* 内部循环调用 delay_us(1000) */

#endif /* __DELAY_H */
