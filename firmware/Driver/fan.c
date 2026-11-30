#include "fan.h"

/* ============================================================
 * PWM 时基:72MHz / (PSC+1=1) / (ARR+1=3600) = 20kHz
 * 占空比分辨率 1/3600,转速 1% = CCR 步进 36(20kHz 无可闻啸叫)
 * ============================================================ */
#define FAN_CCR_MAX   3600

static uint8_t s_dir = FAN_OFF;     /* 当前方向状态(镜像) */
static uint8_t s_pct = 0;           /* 当前转速 0~100(镜像) */

/* 按当前 s_dir/s_pct 驱动 AIB 方向线 + AIA 占空比
 * 反转时占空比取互补值:AIB=1 时 AIA=高 的部分是"刹车",
 * 真正的反转占比 = 100-d,故 CCR 取 (100-pct),对外语义统一为"pct=转速" */
static void fan_apply(void)
{
    switch (s_dir) {
    case FAN_CW:
        GPIO_WriteBit(GPIOA, GPIO_Pin_1, Bit_RESET);                        /* AIB=0 */
        TIM2->CCR1 = (uint16_t)(s_pct * (FAN_CCR_MAX / 100));               /* 占空比 = 转速 */
        break;
    case FAN_CCW:
        GPIO_WriteBit(GPIOA, GPIO_Pin_1, Bit_SET);                          /* AIB=1 */
        TIM2->CCR1 = (uint16_t)((100 - s_pct) * (FAN_CCR_MAX / 100));       /* 互补占空比 */
        break;
    case FAN_BRAKE:
        GPIO_WriteBit(GPIOA, GPIO_Pin_1, Bit_SET);                          /* AIB=1 */
        TIM2->CCR1 = FAN_CCR_MAX;                                           /* AIA 恒高 → 1,1 刹车 */
        break;
    case FAN_OFF:
    default:
        GPIO_WriteBit(GPIOA, GPIO_Pin_1, Bit_RESET);                        /* AIB=0 */
        TIM2->CCR1 = 0;                                                     /* AIA 恒低 → 0,0 待机 */
        break;
    }
}

void fan_init(void)
{
    GPIO_InitTypeDef gpio;
    TIM_TimeBaseInitTypeDef t;
    TIM_OCInitTypeDef oc;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    /* AIB = PA1:普通推挽 GPIO(方向线) */
    gpio.GPIO_Pin   = GPIO_Pin_1;
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(GPIOA, &gpio);

    /* AIA = PA0:复用推挽(TIM2_CH1 PWM 输出,引脚控制权交给定时器) */
    gpio.GPIO_Pin   = GPIO_Pin_0;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &gpio);

    /* TIM2 时基:72MHz / 1 / 3600 = 20kHz */
    TIM_TimeBaseStructInit(&t);
    t.TIM_Prescaler   = 0;
    t.TIM_Period      = FAN_CCR_MAX - 1;
    t.TIM_CounterMode = TIM_CounterMode_Up;
    TIM_TimeBaseInit(TIM2, &t);

    /* CH1 PWM 模式 1:CNT < CCR 输出高 */
    TIM_OCStructInit(&oc);
    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_Pulse       = 0;
    TIM_OC1Init(TIM2, &oc);
    TIM_OC1PreloadConfig(TIM2, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM2, ENABLE);

    TIM_Cmd(TIM2, ENABLE);

    s_dir = FAN_OFF;
    s_pct = 0;
    fan_apply();
}

/* OFF 停 / CW·CCW 全速启动 / BRAKE 刹车 */
void fan_set(fan_state_e s)
{
    if (s == FAN_CW || s == FAN_CCW) {
        s_pct = 100;                      /* 方向指令 = 全速 */
    }
    s_dir = (uint8_t)s;
    fan_apply();
}

void fan_drive(uint8_t clockwise, uint8_t pct)
{
    if (pct > 100) pct = 100;
    s_pct = pct;
    s_dir = pct == 0 ? FAN_OFF : (clockwise ? FAN_CW : FAN_CCW);
    fan_apply();
}

/* 调速 0~100%,保持当前方向
 * 0% 即停:方向一并清除(协议约定 speed=0 视为停转,on 上报同步归零)
 * 停转状态下调速>0 = 以正转启动 */
void fan_speed(uint8_t pct)
{
    if (pct > 100) pct = 100;
    s_pct = pct;
    if (pct == 0) {
        s_dir = FAN_OFF;
    } else if (s_dir == FAN_OFF) {
        s_dir = FAN_CW;
    }
    fan_apply();
}

/* 正反切换,转速保持;待机/刹车时 = 正转全速启动 */
void fan_change(void)
{
    if (s_dir == FAN_CW) {
        s_dir = FAN_CCW;
    } else if (s_dir == FAN_CCW) {
        s_dir = FAN_CW;
    } else {
        s_dir = FAN_CW;
        s_pct = 100;
    }
    fan_apply();
}

uint8_t fan_speed_pct(void)
{
    return s_pct;
}

uint8_t fan_state(void)
{
    return s_dir;
}
