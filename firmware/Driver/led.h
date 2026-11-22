#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* 板载 LED4 = PC13,低电平点亮;限流 1kΩ(PC13 驱动上限 2~3mA,亮度偏暗属预期) */
void led_init(void);
void led_on(void);
void led_off(void);
void led_change(void);

#endif /* __LED_H */
