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
 *   半步八拍 4096 拍/输出圈;100% 为 2ms/拍 ≈ 500 拍/s，负载下仍需实测防丢步
 *
 * 时序:半步八拍 A→AB→B→BC→C→CD→D→DA(开帘正序,关帘倒序)
 *   IN1=PB12 相A  IN2=PB13 相B  IN3=PB14 相C  IN4=PB15 相D
 *
 * 非阻塞步进引擎:桌面模式 stepper_tick() 在 1ms SysTick 中断调用,
 * 非桌面模式仍由主循环调用；速度 10..100%，100% 为原 2ms/拍上限。
 *   到拍间隔才走一拍,不卡 DHT11 读取与网络轮询(M3 主循环架构)
 * 到达目标行程自动断相(ULN2003 全关):28BYJ-48 靠减速箱摩擦
 *   自锁保持,持续通电只会发热;断电允许极小滑移,窗帘场景可忽略
 * 位置基准:上电视为关死(0%);断电不记忆位置,复位后从 0 重算
 * ============================================================ */

#define STEPPER_TRAVEL_REV  3          /* 全行程 = 输出轴转 3 圈,按线轮实配再调 */
#define STEPPER_SPEED_DEFAULT 50U
#define STEPPER_SPEED_MIN     10U
#define STEPPER_SPEED_MAX     100U

typedef enum {
    STEPPER_OPEN    = 0,                /* 开帘:正序走拍,行进至 100% */
    STEPPER_CLOSE,                      /* 关帘:倒序走拍,行进至 0% */
    STEPPER_STOPPED                     /* 暂停:停在当前位置,断相 */
} stepper_state_e;

void stepper_init(void);                /* PB12~15 推挽输出,断相,位置=0(关死) */
void stepper_cmd(stepper_state_e s);    /* open=开到100% / close=关到0% / stop=原地暂停 */
void stepper_tick(void);                /* 桌面:1ms中断；其他:主循环。到拍走一步，无追赶连发 */
uint8_t stepper_set_speed(uint32_t pct); /* 0=成功,1=越界；只设速，不启动、不改位置 */
uint8_t stepper_speed_pct(void);        /* 配置档位，不是实测转速 */
uint8_t stepper_busy(void);             /* 1=行进中(上报 moving) */
uint8_t stepper_pos_pct(void);          /* 行程位置 0~100(供上报) */

#endif /* __STEPPER_H */
