#ifndef __STM32F10x_CONF_H
#define __STM32F10x_CONF_H

/* 参数检查宏：DEBUG 模式检查参数合法性，正式版展开为空 */
#ifdef  USE_FULL_ASSERT
#define assert_param(expr) ((expr) ? (void)0 : assert_failed((uint8_t *)__FILE__, __LINE__))
void assert_failed(uint8_t* file, uint32_t line);
#else
#define assert_param(expr) ((void)0)
#endif

/* 只包含当前用到的外设头文件，用到新外设时再解除注释 */
#include "stm32f10x_gpio.h"
#include "stm32f10x_rcc.h"
#include "stm32f10x_tim.h"
#include "stm32f10x_usart.h"
#include "misc.h"               /* NVIC_InitTypeDef(esp8266.c 中断优先级配置) */

#endif /* __STM32F10x_CONF_H */
