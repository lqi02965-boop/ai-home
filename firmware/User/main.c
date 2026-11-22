#include "stm32f10x.h"
#include "led.h"
#include "delay.h"

/* ============================================================
 * AI小智全屋智能 · led_change 测试程序
 * 现象:
 *   ① 上电四灯同时亮 1 秒 → 同时灭 1 秒(整组翻转 LED_ALL)
 *   ② 之后四灯轮流翻转(每 500ms 翻一盏,串口打印轮到谁)
 * 串口:USART2 PA2/PA3,115200-8-N-1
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
    uint8_t i = 0;
    /* 轮转顺序(掩码数组,与 led.h 房间宏对应)+ 打印用名字 */
    static const uint16_t s_seq[4]   = { Living, Kitchen, Bathroom, Bedroom };
    static const char *s_names[4]    = { "Living", "Kitchen", "Bathroom", "Bedroom" };

    delay_init();       /* TIM2 定时器延时,1µs/tick */
    leds_init();        /* 四路推挽输出,默认高电平(全灭) */
    uart2_init();
    uart2_send("AIHome stm32_driver boot | led_change test | USART2@115200\r\n");

    /* 测试 1:整组翻转 LED_ALL —— 上电四灯同时亮 1s 再同时灭 1s */
    led_change(LED_ALL);
    uart2_send("[test1] LED_ALL toggled -> all ON\r\n");
    delay_ms(1000);
    led_change(LED_ALL);
    uart2_send("[test1] LED_ALL toggled -> all OFF\r\n");
    delay_ms(1000);

    /* 测试 2:单灯轮流翻转,每 500ms 轮到下一盏 */
    while (1) {
        led_change(s_seq[i]);
        uart2_send("[test2] toggle: ");
        uart2_send(s_names[i]);
        uart2_send("\r\n");
        delay_ms(500);
        i = (i + 1) % 4;
    }
}
