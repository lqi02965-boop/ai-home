#ifndef __DELAY_H
#define __DELAY_H

#include "stm32f10x.h"

/* 定时器延时:TIM2,预分频 72 → 1MHz,1 tick = 1µs
 * TIM3 留给舵机 PWM,TIM1 留给摄像头 XCLK(暂缓),不要挪用 */
void delay_init(void);
void delay_us(uint16_t us);       /* 单次上限 65535µs */
void delay_ms(uint32_t ms);       /* 内部循环调用 delay_us */

#endif /* __DELAY_H */
