#ifndef __STEPPER_H
#define __STEPPER_H

#include "stm32f10x.h"

/* ============================================================
 * 28BYJ-48 步进电机驱动(智能窗帘 F4)+ ULN2003 达林顿阵列
 *
 * 引脚(立项书 §9.1 已登记,无冲突):
 *   PB12 ~ PB15 → ULN2003 IN1 ~ IN4,推挽输出
 *   五线制:中间红线接 5V,四相线按橙/粉/黄/蓝对入 IN1~IN4
 *
 * 28BYJ-48 参数:
 *   内转子 11.25°/整步(32 整步/内圈)× 减速比 1:64 → 输出轴
 *   半步八拍 4096 拍/输出圈;拍间隔 2ms ≈ 500 拍/s(5V 安全转速)
 *
 * 时序:半步八拍 A→AB→B→BC→C→CD→D→DA(开帘正序,关帘倒序)
 *   IN1=PB12 相A  IN2=PB13 相B  IN3=PB14 相C  IN4=PB15 相D
 *
 * 非阻塞步进引擎:stepper_tick() 由主循环按 1ms 节拍调用,
 *   到拍间隔才走一拍,不卡 DHT11 读取与网络轮询(M3 主循环架构)
 * 到达目标行程自动断相(ULN2003 全关):28BYJ-48 靠减速箱摩擦
 *   自锁保持,持续通电只会发热;断电允许极小滑移,窗帘场景可忽略
 * 位置基准:上电视为关死(0%);断电不记忆位置,复位后从 0 重算
 * ============================================================ */

#define STEPPER_TRAVEL_REV  3u          /* 全行程 = 输出轴转 3 圈,按线轮实配再调 */

typedef enum {
    STEPPER_OPEN    = 0,                /* 开帘:正序走拍,行进至 100% */
    STEPPER_CLOSE,                      /* 关帘:倒序走拍,行进至 0% */
    STEPPER_STOPPED                     /* 暂停:停在当前位置,断相 */
} stepper_state_e;

void stepper_init(void);                /* PB12~15 推挽输出,断相,位置=0(关死) */
void stepper_cmd(stepper_state_e s);    /* open=开到100% / close=关到0% / stop=原地暂停 */
void stepper_tick(void);                /* 主循环 1ms 调用:到拍走一拍,到行程自动断相 */
uint8_t stepper_busy(void);             /* 1=行进中(上报 moving) */
uint8_t stepper_pos_pct(void);          /* 行程位置 0~100(供上报) */

#endif /* __STEPPER_H */
