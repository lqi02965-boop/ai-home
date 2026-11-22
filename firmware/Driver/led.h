#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* ============================================================
 * 四路外接 LED:宏定义(房间名 → GPIO 掩码)
 * 全部同端口 GPIOB、同一极性(高电平亮:引脚 → 220Ω → LED → GND,拉电流)
 * 四个脚都是普通 GPIO,无 JTAG/特殊功能纠缠,无需任何释放操作
 *
 *   Bathroom  浴室  PB0  GPIO_Pin_0
 *   Living    客厅  PB1  GPIO_Pin_1
 *   Kitchen   厨房  PB5  GPIO_Pin_5
 *   Bedroom   卧室  PB6  GPIO_Pin_6
 *
 * 增删灯:改宏 + leds_init 里 all 掩码,接口不动;房间↔引脚想换,交换宏即可
 * ============================================================ */

void leds_init(void);               /* GPIO 配置:推挽输出,默认高电平(全灭) */
void led_change(uint16_t pin);      /* 电平转换(翻转):led_change(Bathroom) 灯亮↔灭取反 */

#define LED_PORT    GPIOB
#define Bathroom    GPIO_Pin_0      /* 浴室 PB0 */
#define Living      GPIO_Pin_1      /* 客厅 PB1 */
#define Kitchen     GPIO_Pin_5      /* 厨房 PB5 */
#define Bedroom     GPIO_Pin_6      /* 卧室 PB6 */
#define LED_ALL     (Living | Kitchen | Bathroom | Bedroom)

/* ============================================================
 * id 化接口(NET 命令/上报用,2026-11-22 审查 P1 修复)
 * 房间编号 ↔ GPIO 掩码桥接:协议 room 名(living/kitchen/bath/bed)
 * → apply_command 映射成 id → 本组接口执行/取态;
 * 与上面宏共用同一引脚表,顺序即桥接表顺序
 * ============================================================ */
typedef enum {
    LED_LIVING = 0,     /* 客厅 PB1 ↔ Living */
    LED_KITCHEN,        /* 厨房 PB5 ↔ Kitchen */
    LED_BATH,           /* 浴室 PB0 ↔ Bathroom */
    LED_BED,            /* 卧室 PB6 ↔ Bedroom */
    LED_NUM             /* 房间数(id 越界判据) */
} led_room_e;

void led_on(uint8_t id);        /* 点亮:id 越界忽略 */
void led_off(uint8_t id);       /* 熄灭:id 越界忽略 */
uint8_t led_state(uint8_t id);  /* 1=亮 0=灭(按引脚实读);id 越界返回 0 */

#endif /* __LED_H */
