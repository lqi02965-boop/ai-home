#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

/* 定时器延时(TIM2):轮询法,无中断,阻塞精确
 * 时基:预分频 PSC+1=72 → 1MHz,1 tick = 1µs;ARR 顶格 0xFFFF 自由跑
 * TIM3 留给舵机 PWM,TIM1 留给摄像头 XCLK(暂缓),不要挪用
 * 原理详解:D:\knowledge\单片机基础\delay.md */
void delay_init(void);
void delay_us(uint16_t us);       /* 单次上限 65535µs;实际延时 ≥ 目标 */
void delay_ms(uint32_t ms);       /* 内部循环调用 delay_us(1000) */

#endif /* __DELAY_H */
