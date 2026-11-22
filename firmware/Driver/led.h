#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* ============================================================
 * 四路外接 LED:宏定义(房间名 → GPIO 掩码),驱动实现待定
 * 全部同端口 GPIOB、同一极性(高电平亮:引脚 → 220Ω → LED → GND,拉电流)
 *
 *   Bathroom  浴室  PB3  GPIO_Pin_3   ⚠️ JTDO,复位后属 JTAG(实现时需关 JTAG 留 SWD)
 *   Living    客厅  PB4  GPIO_Pin_4   ⚠️ NJTRST,同上
 *   Kitchen   厨房  PB5  GPIO_Pin_5
 *   Bedroom   卧室  PB6  GPIO_Pin_6
 *
 * 实现方案待定:led.c 暂为空壳,想好怎么写后再补(立项书 §9 登记同步做)
 * ============================================================ */

void leds_init(void);               /* GPIO 配置:推挽输出,默认高电平(全灭) */

#define LED_PORT    GPIOB
#define Bathroom    GPIO_Pin_3      /* 浴室 PB3 */
#define Living      GPIO_Pin_4      /* 客厅 PB4 */
#define Kitchen     GPIO_Pin_5      /* 厨房 PB5 */
#define Bedroom     GPIO_Pin_6      /* 卧室 PB6 */
#define LED_ALL     (Living | Kitchen | Bathroom | Bedroom)

#endif /* __LED_H */
