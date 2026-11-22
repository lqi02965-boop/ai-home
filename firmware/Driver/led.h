#ifndef __LED_H
#define __LED_H

#include "stm32f10x.h"

/* ============================================================
 * 四路灯 ID(宏定义版;与小程序 state 帧 led.living/kitchen/bath/bed 一一对应)
 *
 * 引脚(立项书 §9.1 v0.5):
 *   LED_LIVING   客厅  PB3   220Ω,高电平亮(引脚→220Ω→LED→GND,拉电流)
 *   LED_KITCHEN  厨房  PB4   同上
 *   LED_BATH     浴室  PB5   同上
 *   LED_BED      卧室  PC13  板载灯,1kΩ 限流,低电平亮(弱驱动,亮度偏暗属预期)
 *
 * ⚠️ PB3/PB4/PB5 复位后默认是 JTAG 调试脚,leds_init() 内部已做
 *    「关 JTAG 留 SWD」释放;增删灯时:ID 手工编号 + LED_NUM 手工同步
 * ============================================================ */

#define LED_LIVING   0      /* 客厅 PB3 */
#define LED_KITCHEN  1      /* 厨房 PB4 */
#define LED_BATH     2      /* 浴室 PB5 */
#define LED_BED      3      /* 卧室 PC13(板载) */
#define LED_NUM      4      /* 灯总数:增删灯时手工同步 */

void leds_init(void);           /* 释放 JTAG → 配四路 GPIO,默认全灭 */
void led_on(uint8_t id);        /* 亮 */
void led_off(uint8_t id);       /* 灭 */
void led_change(uint8_t id);    /* 翻转 */
uint8_t led_state(uint8_t id);  /* 读镜像状态(1=亮),供 M3 上报 state 帧 */

#endif /* __LED_H */
