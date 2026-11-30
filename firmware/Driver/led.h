#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* ============================================================
 * 四路外接 LED:宏定义(房间名 → GPIO 掩码)
 * 全部同端口 GPIOB、同一极性。
 *
 * ★ 极性:低电平亮(灌电流 sink 接法,2026-11-24 决策)
 *   5V → 220Ω → LED正极 → LED负极 → GPIO
 *   - GPIO 输出 0 → 电流 5V→LED→GPIO→GND → 点亮(≈8mA)
 *   - GPIO 输出 1 → 3.3V 顶不穿 LED 的 Vf(3.0~3.2V) → 熄灭
 *   为什么用 5V:本项目 LED 为 F5 蓝发蓝(Vf 3.0~3.2V),3.3V 直驱压差过小
 *   只有 0.4~1.4mA(额定 20mA 的 2~7%),极暗。详见立项书 §9.1 注。
 *   灌电流能力:数据手册 VOL(IIO=8mA) ≤ 0.4V,单路 8.2mA 在标称点上;
 *   各路必须串限流电阻,电源与 MCU 共地。
 *
 *   Living    客厅  PB5  GPIO_Pin_5
 *   Kitchen   厨房  PB6  GPIO_Pin_6
 *   Bathroom  浴室  PB7  GPIO_Pin_7
 *   Bedroom   卧室  PB8  GPIO_Pin_8
 *   2026-11-26:按核心板丝印,四脚同在下侧且物理连续(USB 在左、SWD 在右)。
 *
 * 增删灯:改宏 + leds_init 里 all 掩码,接口不动;房间↔引脚想换,交换宏即可
 * ============================================================ */

void leds_init(void);               /* GPIO 配置:推挽输出,默认高电平(低电平亮 ⇒ 全灭) */
void led_change(uint16_t pin);      /* 电平转换(翻转):led_change(Bathroom) 灯亮↔灭取反 */

#define LED_PORT    GPIOB
#define Bathroom    GPIO_Pin_7      /* 浴室 PB7 */
#define Living      GPIO_Pin_5      /* 客厅 PB5 */
#define Kitchen     GPIO_Pin_6      /* 厨房 PB6 */
#define Bedroom     GPIO_Pin_8      /* 卧室 PB8 */
#define LED_ALL     (Living | Kitchen | Bathroom | Bedroom)

/* ============================================================
 * id 化接口(NET 命令/上报用,2026-11-22 审查 P1 修复)
 * 房间编号 ↔ GPIO 掩码桥接:协议 room 名(living/kitchen/bath/bed)
 * → apply_command 映射成 id → 本组接口执行/取态;
 * 与上面宏共用同一引脚表,顺序即桥接表顺序
 * ============================================================ */
typedef enum {
    LED_LIVING = 0,     /* 客厅 PB5 ↔ Living */
    LED_KITCHEN,        /* 厨房 PB6 ↔ Kitchen */
    LED_BATH,           /* 浴室 PB7 ↔ Bathroom */
    LED_BED,            /* 卧室 PB8 ↔ Bedroom */
    LED_NUM             /* 房间数(id 越界判据) */
} led_room_e;

void led_on(uint8_t id);        /* 点亮:id 越界忽略 */
void led_off(uint8_t id);       /* 熄灭:id 越界忽略 */
uint8_t led_state(uint8_t id);  /* 1=亮 0=灭(按引脚实读);id 越界返回 0 */

#endif /* __LED_H */
