#include "led.h"

/* ============================================================
 * 关键前置:释放 PB3/PB4
 * PB3 = JTDO、PB4 = NJTRST,复位后 SWJ 默认 = JTAG + SWD 全开,
 * 不释放的话这两脚 GPIO_Init 写了也不出电平(PB5/PB6 本就自由,一并配置无副作用)。
 *
 * GPIO_Remap_SWJ_JTAGDisable = 关 JTAG、留 SWD —— 唯一正确选择:
 *   ⚠️ 千万别用 GPIO_Remap_SWJ_Disable(把 SWD 也关了,ST-Link 烧不进去)
 *   ⚠️ 必须在配置引脚之前调用,且 AFIO 时钟要先开
 * ============================================================ */
static void leds_release_jtag(void)
{
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);
}

/* ============================================================
 * LED GPIO 配置(用户指定):
 *   四路全部推挽输出(GPIO_Mode_Out_PP),Speed 2MHz(最低够用档)
 *   默认输出高电平 —— 高电平亮接法下即"全灭"状态
 * 控制函数(on/off/change/state)待定,另行设计
 * ============================================================ */
void leds_init(void)
{
    GPIO_InitTypeDef gpio;

    leds_release_jtag();                                  /* 先释放 PB3/PB4 的 JTAG 占用 */

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB, ENABLE); /* GPIOB 时钟 */

    gpio.GPIO_Pin  = LED_ALL;                             /* 四路一次性配置 */
    gpio.GPIO_Mode = GPIO_Mode_Out_PP;                    /* 推挽输出 */
    gpio.GPIO_Speed = GPIO_Speed_2MHz;                    /* 最低够用档 */
    GPIO_Init(LED_PORT, &gpio);

    LED_PORT->BSRR = LED_ALL;                             /* 默认高电平(全灭);GPIO_SetBits 等价 */
}
