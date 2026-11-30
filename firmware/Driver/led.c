#include "led.h"

/* ============================================================
 * LED GPIO 配置:
 *   四路全部推挽输出(GPIO_Mode_Out_PP),Speed 2MHz(最低够用档)
 *   默认输出高电平 —— 低电平亮(灌电流)接法下即"全灭"状态
 * 控制接口两组并存:
 *   掩码组 led_change(mask) —— 本地测试用
 *   id 组   led_on/off/state(id) —— NET 命令/上报用(下方)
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

/* ============================================================
 * id 化控制接口(NET 命令/上报用,2026-11-22 审查 P1 修复)
 * 桥接表顺序与 led_room_e 严格对应;BSRR 单写置位/清零,
 * 原子且不扰动其他三路
 *
 * ★ 极性:低电平亮(灌电流)。故 led_on = 写低(BSRR 高 16 位),
 *   led_off = 写高(BSRR 低 16 位),与函数名语义保持一致。
 * ============================================================ */
static const uint16_t s_room_mask[LED_NUM] = { Living, Kitchen, Bathroom, Bedroom };

void led_on(uint8_t id)
{
    if (id < LED_NUM) {
        LED_PORT->BSRR = (uint32_t)s_room_mask[id] << 16;   /* 写低 → 点亮 */
    }
}

void led_off(uint8_t id)
{
    if (id < LED_NUM) {
        LED_PORT->BSRR = s_room_mask[id];                   /* 写高 → 熄灭 */
    }
}

/* 按引脚实读:1=亮 0=灭;id 越界返回 0
 * ★ 低电平亮:IDR 为 0 表示点亮,故取反 */
uint8_t led_state(uint8_t id)
{
    if (id >= LED_NUM) {
        return 0;
    }
    return (LED_PORT->IDR & s_room_mask[id]) ? 0 : 1;
}
