#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* ============================================================
 * 四路灯驱动(与小程序 state 帧的 led.living/kitchen/bath/bed 一一对应)
 *
 * 引脚(立项书 §9.1 v0.5):
 *   LED_LIVING  客厅  PB3   220Ω,高电平亮(引脚→220Ω→LED→GND,拉电流)
 *   LED_KITCHEN 厨房  PB4   同上
 *   LED_BATH    浴室  PB5   同上
 *   LED_BED     卧室  PC13  板载灯,1kΩ 限流,低电平亮(弱驱动,亮度偏暗属预期)
 *
 * ⚠️ PB3/PB4/PB5 复位后默认是 JTAG 调试脚(JTDO/NJTRST),
 *    leds_init() 内部已做「关 JTAG 留 SWD」释放(GPIO_PinRemapConfig),
 *    若接反了高/低亮语义,改 led.c 里 s_leds[] 的 on_level 即可
 * ============================================================ */

typedef enum {
    LED_LIVING  = 0,      /* 客厅 PB3 */
    LED_KITCHEN,          /* 厨房 PB4 */
    LED_BATH,             /* 浴室 PB5 */
    LED_BED,              /* 卧室 PC13(板载) */
    LED_NUM
} led_id_e;

void leds_init(void);                 /* 释放 JTAG → 配四路 GPIO,默认全灭 */
void led_on(led_id_e id);             /* 亮 */
void led_off(led_id_e id);            /* 灭 */
void led_change(led_id_e id);         /* 翻转 */
uint8_t led_state(led_id_e id);       /* 读镜像状态(1=亮),供 M3 上报 state 帧 */

#endif /* __LED_H */
