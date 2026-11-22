#include "led.h"

/* 板载 LED4:PC13 推挽输出,低电平点亮;限流 1kΩ */
void led_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC, ENABLE);

    gpio.GPIO_Pin   = GPIO_Pin_13;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOC, &gpio);

    GPIO_WriteBit(GPIOC, GPIO_Pin_13, Bit_SET);   /* 复位后默认灭 */
}

void led_on(void)  { GPIO_WriteBit(GPIOC, GPIO_Pin_13, Bit_RESET); }
void led_off(void) { GPIO_WriteBit(GPIOC, GPIO_Pin_13, Bit_SET); }

void led_change(void)
{
    GPIOC->ODR ^= GPIO_Pin_13;   /* ODR 异或掩码:只翻 bit13,亮↔灭取反 */
}
