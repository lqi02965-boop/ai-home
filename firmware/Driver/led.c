#include "led.h"

/* ============================================================
 * 四路灯配置表:端口 / 掩码 / 高电平是否点亮
 * 接线约定:PB3~PB5 → 220Ω → LED → GND(写 1 亮);PC13 板载固定低亮
 * 新增/改灯只动这张表和 led.h 的 ID 宏,接口不动
 * ============================================================ */
typedef struct {
    GPIO_TypeDef *port;
    uint16_t      pin;
    uint8_t       on_level;   /* 1 = 输出高电平点亮(拉电流);0 = 输出低电平点亮(灌电流) */
} led_cfg_t;

static const led_cfg_t s_leds[LED_NUM] = {
    [LED_LIVING]  = { GPIOB, GPIO_Pin_3,  1 },
    [LED_KITCHEN] = { GPIOB, GPIO_Pin_4,  1 },
    [LED_BATH]    = { GPIOB, GPIO_Pin_5,  1 },
    [LED_BED]     = { GPIOC, GPIO_Pin_13, 0 },   /* 板载:低电平亮 */
};

/* 状态镜像:PB3~5 混合极性后 ODR 异或不通用,改用镜像 + WriteBit,顺便供上报 */
static uint8_t s_state[LED_NUM];

/* ============================================================
 * 关键前置:释放 PB3/PB4/PB5(以及 PA15)
 * 复位后 SWJ 默认 = JTAG + SWD 全开,PB3/4/5 被 JTAG 占用,
 * 不释放的话 GPIO_Init 写了也不出电平。
 *
 * GPIO_Remap_SWJ_JTAGDisable = 关 JTAG、留 SWD —— 唯一正确选择:
 *   ⚠️ 千万别用 GPIO_Remap_SWJ_Disable(把 SWD 也关了,ST-Link 烧不进去)
 *   ⚠️ 必须在配置 PB3/4/5 之前调用,且 AFIO 时钟要先开
 * ============================================================ */
static void leds_release_jtag(void)
{
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_AFIO, ENABLE);
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_JTAGDisable, ENABLE);
}

void leds_init(void)
{
    GPIO_InitTypeDef gpio;
    uint8_t i;

    leds_release_jtag();

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB | RCC_APB2Periph_GPIOC, ENABLE);

    gpio.GPIO_Mode  = GPIO_Mode_Out_PP;
    gpio.GPIO_Speed = GPIO_Speed_2MHz;      /* 最低够用档:压摆率详见知识库 gpio.md */
    for (i = 0; i < LED_NUM; i++) {
        gpio.GPIO_Pin = s_leds[i].pin;
        GPIO_Init(s_leds[i].port, &gpio);
        s_state[i] = 0;
        led_off(i);                       /* 默认全灭 */
    }
}

void led_on(uint8_t id)
{
    if (id >= LED_NUM) return;
    GPIO_WriteBit(s_leds[id].port, s_leds[id].pin,
                  (BitAction)s_leds[id].on_level);
    s_state[id] = 1;
}

void led_off(uint8_t id)
{
    if (id >= LED_NUM) return;
    GPIO_WriteBit(s_leds[id].port, s_leds[id].pin,
                  (BitAction)!s_leds[id].on_level);
    s_state[id] = 0;
}

void led_change(uint8_t id)
{
    if (id >= LED_NUM) return;
    if (s_state[id]) led_off(id);
    else             led_on(id);
}

uint8_t led_state(uint8_t id)
{
    return (id < LED_NUM) ? s_state[id] : 0;
}
