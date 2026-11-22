#ifndef __FAN_H
#define __FAN_H

#include "stm32f10x.h"

/* ============================================================
 * 直流风扇驱动(L9110S 电机驱动,通道 A)
 * 引脚(立项书 §9.1):AIA = PA4,AIB = PA5,推挽输出
 *
 * L9110S 单通道真值表:
 *   AIA  AIB   →  状态
 *    0    0    →  待机(滑行,风扇自转停下)
 *    1    0    →  正转(CW)
 *    0    1    →  反转(CCW)
 *    1    1    →  刹车(急停)
 *
 * 双通道芯片:通道 B(BIA/BIB)未使用,留给第二个风扇/设备
 * 调速(如需):对 IA/IB 做 PWM 即可,当前仅开关+换向
 * ============================================================ */

typedef enum {
    FAN_OFF   = 0,      /* 待机 0 0 */
    FAN_CW,             /* 正转 1 0 */
    FAN_CCW,            /* 反转 0 1 */
    FAN_BRAKE           /* 刹车 1 1 */
} fan_state_e;

void fan_init(void);            /* PA4/PA5 推挽输出,默认待机 */
void fan_set(fan_state_e s);    /* 设置运行状态(按真值表驱动两线) */
void fan_change(void);          /* 正反切换;待机时默认正转启动 */
uint8_t fan_state(void);        /* 当前状态(0 待机/1 正转/2 反转/3 刹车),供上报 */

#endif /* __FAN_H */
