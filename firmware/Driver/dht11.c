#include "dht11.h"
#include "delay.h"

/* 固定等待用 delay_us(DWT),电平翻转等待自算超时,共用同一时基 */



static void dht11_low(void)
{
    GPIO_WriteBit(DHT11_PORT, DHT11_PIN, Bit_RESET);   /* 开漏拉低 */
}

static void dht11_high(void)
{
    GPIO_WriteBit(DHT11_PORT, DHT11_PIN, Bit_SET);     /* 开漏释放,外部 4.7k 拉高 */
}

/* 等待引脚到达期望电平:level=0 低 / 1 高;超时返回 1 */
static uint8_t dht11_wait(uint8_t level)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = DHT11_TIMEOUT_US * (SystemCoreClock / 1000000);

    while (GPIO_ReadInputDataBit(DHT11_PORT, DHT11_PIN) != level) {
        if ((DWT->CYCCNT - start) >= ticks) {
            return 1;
        }
    }
    return 0;
}

void dht11_init(void)
{
    GPIO_InitTypeDef gpio;

    RCC_APB2PeriphClockCmd(DHT11_RCC, ENABLE);

    gpio.GPIO_Pin   = DHT11_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_Out_OD;    /* 开漏:写 1 靠外部 4.7k 上拉 */
    gpio.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(DHT11_PORT, &gpio);

    dht11_high();   /* 释放总线;上电后约 1s 内自检,首读别太早 */
}

/* 一次完整读取:起始 → 应答 → 40bit → 校验
 * 返回 0=成功 / 1=无应答或时序超时 / 2=校验和错误 */
uint8_t dht11_read(dht11_data_t *out)
{
    uint8_t data[5] = {0};
    uint8_t i, j;

    /* 1. 起始信号:拉低 ≥18ms → 释放 30µs(手册 20~40µs) */
    dht11_low();
    delay_ms(20);
    dht11_high();
    delay_us(30);

    /* 2. 应答:80µs 低 + 80µs 高,高结束即进入数据位 */
    if (dht11_wait(0)) return 1;
    if (dht11_wait(1)) return 1;
    if (dht11_wait(0)) return 1;

    /* 3. 40bit,MSB 先行:每 bit 50µs 低起头,
     *    进高电平后延时 40µs 采样(高=1,已回落=0) */
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 8; j++) {
            data[i] <<= 1;
            if (dht11_wait(1)) return 1;    /* 等 50µs 低结束 */
            delay_us(DHT11_SAMPLE_US);
            data[i] |= GPIO_ReadInputDataBit(DHT11_PORT, DHT11_PIN);
            if (dht11_wait(0)) return 1;    /* 等高电平结束 */
        }
    }

    /* 4. 校验:前 4 字节之和的低 8 位 */
    if ((uint8_t)(data[0] + data[1] + data[2] + data[3]) != data[4]) {
        return 2;
    }

    out->humi_int = data[0];
    out->humi_dec = data[1];
    out->temp_int = data[2];
    out->temp_dec = data[3];
    return 0;
}
