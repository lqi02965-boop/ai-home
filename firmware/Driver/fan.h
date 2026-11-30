#ifndef __FAN_H
#define __FAN_H

#include "stm32f10x.h"

/* ============================================================
 * 直流风扇驱动(L9110S 通道 A)+ PWM 调速 0~100%(v0.7)
 *
 * 引脚(v0.7 更新:旧 PA4/PA5 无定时器复用,做不了硬件 PWM):
 *   AIA = PA0 —— TIM2_CH1 PWM 输出,20kHz,占空比 = 转速
 *   AIB = PA1 —— GPIO 推挽,方向线
 *
 * 方向逻辑(AIA 出 PWM,AIB 定方向):
 *   AIB=0 + AIA 占空比 d  → 正转,速度 ≈ d%
 *   AIB=1 + AIA 占空比 d  → 反转,速度 ≈ (100-d)%(内部自动换算)
 *   占空比 0 + AIB=0      → 待机
 *   AIA 恒高 + AIB=1      → 刹车
 *
 * L9110S 真值表(单通道):0 0 待机 / 1 0 正转 / 0 1 反转 / 1 1 刹车
 * TIM2 已被 PWM 占用:延时函数已改用内核 DWT(delay.c),互不冲突
 * 双通道芯片:通道 B(BIA/BIB)未用,留第二个风扇/设备
 * ============================================================ */

typedef enum {
    FAN_OFF   = 0,      /* 待机 */
    FAN_CW,             /* 正转 */
    FAN_CCW,            /* 反转 */
    FAN_BRAKE           /* 刹车 */
} fan_state_e;

void fan_init(void);                /* PWM 20kHz 初始化,默认停转 */
void fan_set(fan_state_e s);        /* OFF 停 / CW·CCW 全速 / BRAKE 刹车 */
void fan_drive(uint8_t clockwise, uint8_t pct); /* 原子更新方向/速度，无全速中间态 */
void fan_speed(uint8_t pct);        /* 转速 0~100%(保持当前方向;0%=停且方向清除;停转时调速=正转启动) */
void fan_change(void);              /* 正反切换,转速保持;停转时=正转全速 */
uint8_t fan_speed_pct(void);        /* 当前转速 0~100,供上报 */
uint8_t fan_state(void);            /* 当前方向状态(供上报) */

#endif /* __FAN_H */
