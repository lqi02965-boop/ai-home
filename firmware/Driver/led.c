#include "led.h"

/* ============================================================
 * LED GPIO 配置(用户指定):
 *   四路全部推挽输出(GPIO_Mode_Out_PP),Speed 2MHz(最低够用档)
 *   默认输出高电平 —— 高电平亮接法下即"全灭"状态
 * 控制函数(on/off/change/state)待定,另行设计
 * ============================================================ */
void leds_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); /* GPIOB 时钟 */

    gpio.GPIO_Pin  = LED_ALL;                             /* 四路一次性配置 */
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;                    /* 推挽输出 */
    gpio.GPIO_Speed = GPIO_Speed_2MHz;                    /* 最低够用档 */
    GPIO_Init(LED_PORT, &gpio);

    LED_PORT->BSRR = LED_ALL;                             /* 默认高电平(全灭);GPIO_SetBits 等价 */
}

/* ============================================================
 * 电平转换(翻转):参数 = 房间宏
 * 原理:ODR 异或掩码——掩码里为 1 的位取反、为 0 的位保持,
 *       因此只翻转目标引脚,亮↔灭来回切
 * 用法:led_change(Bathroom) 单灯翻转;led_change(LED_ALL) 四灯一起翻转
 * ============================================================ */
void led_change(uint16_t pin)
{
    LED_PORT->ODR ^= pin;
}
