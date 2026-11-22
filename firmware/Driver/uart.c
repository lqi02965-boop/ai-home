#include "uart.h"

/* USART2 初始化:PA2 TX 复用推挽 + PA3 RX 浮空输入,115200-8-N-1
 * USART2 挂 APB1(36MHz),波特率由库函数按 PCLK1 自动算 BRR
 * 对端(RX)是强推挽驱动,故 RX 配浮空输入即可 */
void uart2_init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);   /* GPIOA */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);  /* USART2 挂 APB1(36MHz) */

    gpio.GPIO_Pin   = GPIO_Pin_2;             /* PA2 TX:复用推挽 */
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;        /* 压摆率按"够用的最低档" */
    GPIO_Init(GPIOA, &gpio);

    gpio.GPIO_Pin   = GPIO_Pin_3;             /* PA3 RX:浮空输入 */
    gpio.GPIO_Mode  = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &gpio);

    usart.USART_BaudRate            = 115200;
    usart.USART_WordLength          = USART_WordLength_8b;
    usart.USART_StopBits            = USART_StopBits_1;
    usart.USART_Parity              = USART_Parity_No;
    usart.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    usart.USART_Mode                = USART_Mode_Tx;
    USART_Init(USART2, &usart);
    USART_Cmd(USART2, ENABLE);
}

/* 阻塞式字符串发送:逐字节等 TXE,末尾等 TC 确保整包发完 */
void uart2_send(const char *s)
{
    while (*s) {
        while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET) { }
        USART_SendData(USART2, (uint16_t)(*s++));
    }
    while (USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET) { }
}

/* 输出一行日志:字符串 + 自动补 \r\n 换行 */
void uart2_println(const char *s)
{
    uart2_send(s);
    uart2_send("\r\n");
}
