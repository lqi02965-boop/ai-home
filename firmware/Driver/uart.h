#ifndef __UART_H
#define __UART_H

#include "stm32f10x.h"

/* 调试串口:USART2,PA2(TX)/PA3(RX),115200-8-N-1,仅发送
 * 引脚真源:立项书 §9;压摆率 2MHz 最低够用档(详见知识库 gpio.md) */
void uart2_init(void);
void uart2_send(const char *s);     /* 发送以 \0 结尾的字符串,阻塞式 */
void uart2_println(const char *s);  /* 发送字符串 + 自动换行(一行一条日志) */

#endif /* __UART_H */
