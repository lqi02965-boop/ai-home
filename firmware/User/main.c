#include "stm32f10x.h"
#include "led.h"
#include "delay.h"

/* ============================================================
 * AI小智全屋智能 · M1/M2:驱动分层后的 main,只留业务流程
 * 四路灯 led.c(客厅/厨房/浴室/卧室)、delay.c(TIM2) 见 Driver/
 * uart2 暂留 main(调试设施),M2 视需要再抽 uart.c
 * ============================================================ */

static void uart2_init(void)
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
    uint8_t i, j;

    delay_init();       /* TIM2 定时器延时,1µs/tick */
    leds_init();        /* 四路灯:释放 JTAG(PB3~5)+ 配 GPIO,默认全灭 */
    uart2_init();
    uart2_send("AIHome stm32_driver boot | 4LED ready | TIM2 delay | USART2@115200\r\n");

    while (1) {
        /* 跑马灯演示:四路依次点亮,接线后每一路都可肉眼验证 */
        for (i = 0; i < LED_NUM; i++) {
            for (j = 0; j < LED_NUM; j++) {
                led_off((led_id_e)j);
            }
            led_on((led_id_e)i);
            delay_ms(300);
        }
    }
}
