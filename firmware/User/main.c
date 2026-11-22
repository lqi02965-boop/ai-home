#include "stm32f10x.h"

/* ============================================================
 * AI小智全屋智能 · M1 固件:PC13 板载灯闪烁 + USART2 打印 boot 信息
 * 主频 72MHz(HSE 8MHz × 9,RTE system_stm32f10x.c 默认配置)
 * 串口:USART2 TX=PA2 RX=PA3,115200-8-N-1
 * ============================================================ */

/* SysTick 轮询延时:72MHz 下 72000 tick = 1ms */
static void delay_ms(volatile uint32_t ms)
{
    SysTick->LOAD = 72000 - 1;
    SysTick->VAL  = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
    while (ms--) {
        while (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)) { }
    }
    SysTick->CTRL = 0;
}

static void led_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    gpio.GPIO_Pin   = GPIO_Pin_13;            /* PC13 板载 LED,低电平亮 */
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOC, &gpio);
}

static void uart2_init(void)
{
    GPIO_InitTypeDef gpio;
    USART_InitTypeDef usart;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);   /* GPIOA */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_USART2, ENABLE);  /* USART2 挂 APB1(36MHz) */

    gpio.GPIO_Pin   = GPIO_Pin_2;             /* PA2 TX:复用推挽 */
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    gpio.GPIO_Speed = GPIO_Speed_50MHz;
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

static void uart2_send(const char *s)
{
    while (*s) {
        while (USART_GetFlagStatus(USART2, USART_FLAG_TXE) == RESET) { }
        USART_SendData(USART2, (uint16_t)(*s++));
    }
    while (USART_GetFlagStatus(USART2, USART_FLAG_TC) == RESET) { }
}

int main(void)
{
    led_init();
    uart2_init();
    uart2_send("AIHome stm32_driver boot | 72MHz | USART2@115200\r\n");

    while (1) {
        GPIO_WriteBit(GPIOC, GPIO_Pin_13, Bit_RESET);   /* 亮 */
        delay_ms(500);
        GPIO_WriteBit(GPIOC, GPIO_Pin_13, Bit_SET);     /* 灭 */
        delay_ms(500);
    }
}
