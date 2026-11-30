#ifndef __SERVO_H
#define __SERVO_H

#include "stm32f10x.h"

/* ============================================================
 * 舵机底层 PWM 驱动(F3 智能开窗)
 * 实物已确认 360°连续旋转型：桌面控制使用 window_motion 限时正反转。
 * 下述角度映射仅供旧位置型接口，不适用于当前实物。
 *
 * 引脚(立项书 §9.1 已登记):
 *   信号 = PA6 —— TIM3_CH1 PWM 输出,50Hz,默认映射无需 remap
 *   供电:独立 5V(立项书电源表:模块 5V → 舵机),棕色 GND / 红色 VCC / 橙色信号
 *
 * 时基:72MHz / (PSC+1=72) = 1MHz(1 计数 = 1µs),ARR+1 = 20000 → 20ms = 50Hz
 * CCR 直接写脉宽 µs:500 ≈ 0° / 1500 ≈ 90° / 2500 ≈ 180°(角分辨率 ≈ 0.18°)
 *
 * 开窗机构标定(推拉窗行程自制,按实测调整两个宏即可):
 *   WINDOW_ANGLE_CLOSED = 关窗位角度
 *   WINDOW_ANGLE_OPEN   = 开窗位角度
 * 若两端点处舵机顶死啸叫,收窄 servo.c 里 SERVO_PULSE_MIN/MAX
 * ============================================================ */

#define SERVO_ANGLE_MIN   0
#define SERVO_ANGLE_MAX   180

#define WINDOW_ANGLE_CLOSED  0    /* 关窗位 */
#define WINDOW_ANGLE_OPEN    90   /* 开窗位(开度 = 100%) */

void servo_init(void);              /* 上电关闭 PWM、PA6 拉低;逻辑关窗,不自动机械归位 */
void servo_set_angle(uint8_t deg);  /* 收到指令后启用 50Hz PWM;角度 0~180°,超界截断 */
uint8_t servo_angle(void);          /* 当前角度(供上报/换算窗开度) */
void servo_disable(void);          /* 关闭控制脉冲，不代表物理断电或关窗 */
uint8_t servo_enabled(void);
void servo_pulse_us(uint16_t pulse_us); /* 低层脉宽接口；360°舵机使用 window_motion 限时控制 */

#endif /* __SERVO_H */
