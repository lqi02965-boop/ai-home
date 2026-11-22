#include "fan.h"

/* 状态镜像:供 fan_state() 查询与 M3 上报 */
static uint8_t s_state = FAN_OFF;

/* PA4/PA5 推挽输出,默认 0 0 = 待机 */
void fan_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    gpio.GPIO_Pin   = GPIO_Pin_4 | GPIO_Pin_5;    /* AIA / AIB */
    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;            /* 最低够用档 */
    GPIO_Init(GPIOA, &gpio);

    GPIO_WriteBit(GPIOA, GPIO_Pin_4, Bit_RESET);  /* IA = 0 */
    GPIO_WriteBit(GPIOA, GPIO_Pin_5, Bit_RESET);  /* IB = 0 → 待机 */
    s_state = FAN_OFF;
}

/* 按真值表驱动两根控制线 */
void fan_set(fan_state_e s)
{
    switch (s) {
    case FAN_CW:                                  /* 正转:1 0 */
        GPIO_WriteBit(GPIOA, GPIO_Pin_4, Bit_SET);
        GPIO_WriteBit(GPIOA, GPIO_Pin_5, Bit_RESET);
        break;
    case FAN_CCW:                                 /* 反转:0 1 */
        GPIO_WriteBit(GPIOA, GPIO_Pin_4, Bit_RESET);
        GPIO_WriteBit(GPIOA, GPIO_Pin_5, Bit_SET);
        break;
    case FAN_BRAKE:                               /* 刹车:1 1 */
        GPIO_WriteBit(GPIOA, GPIO_Pin_4, Bit_SET);
        GPIO_WriteBit(GPIOA, GPIO_Pin_5, Bit_SET);
        break;
    case FAN_OFF:                                 /* 待机:0 0 */
    default:
        GPIO_WriteBit(GPIOA, GPIO_Pin_4, Bit_RESET);
        GPIO_WriteBit(GPIOA, GPIO_Pin_5, Bit_RESET);
        break;
    }
    s_state = (uint8_t)s;
}

/* 正反切换:正转↔反转来回切;待机/刹车状态时默认以正转启动 */
void fan_change(void)
{
    fan_set(s_state == FAN_CW ? FAN_CCW : FAN_CW);
}

uint8_t fan_state(void)
{
    return s_state;
}
