#ifndef __DHT11_H
#define __DHT11_H

#include "stm32f10x.h"
#define DHT11_PORT   GPIOB
#define DHT11_PIN    GPIO_Pin_10
#define DHT11_RCC    RCC_APB2Periph_GPIOB

#define DHT11_TIMEOUT_US   200u    /* 等待翻转超时上限(µs),给足余量 */
#define DHT11_SAMPLE_US    40u     /* 位采样点:0 的高 26~28µs 已回落,1 的高 70µs 仍高 */
/* ============================================================
 * DHT11 温湿度传感器(单总线半双工)
 *
 * 引脚(立项书 §9.1):DATA = PB10,外部 4.7kΩ 上拉
 *
 * 驱动方式:开漏输出 + 直读 IDR
 *   - 开漏写 1 = 释放总线(靠外部 4.7k 拉高),写 0 = 拉低
 *   - F103 在输出模式下 IDR 同样反映引脚实际电平,
 *     因此不必来回切换输入/输出模式,一根线全程开漏
 *
 * 时序(手册):
 *   主机起始:拉低 ≥18ms → 释放总线 → 等 DHT 应答
 *   DHT 应答:80µs 低 + 80µs 高
 *   40bit 数据:每 bit 以 50µs 低起头,高电平时长区分 0/1
 *     0 = 高 26~28µs;1 = 高 70µs → 采样点定在 40µs
 *
 * 数据格式:湿度整数 + 湿度小数 + 温度整数 + 温度小数 + 校验和
 *   校验和 = 前 4 字节之和的低 8 位
 *
 * 注意:
 *   - DHT11 精度 ±2℃ / ±5%RH,小数字节恒为 0(见根 README 已知约束)
 *   - 两次读取间隔须 ≥1s(手册采样周期)
 *   - 所有等待均带超时,传感器不在位时报错返回,不死等
 * ============================================================ */

typedef struct {
    uint8_t humi_int;   /* 湿度整数部分 %RH */
    uint8_t humi_dec;   /* 湿度小数部分(DHT11 恒为 0) */
    uint8_t temp_int;   /* 温度整数部分 ℃ */
    uint8_t temp_dec;   /* 温度小数部分(DHT11 恒为 0) */
} dht11_data_t;

void dht11_init(void);                  /* PB10 开漏输出,释放总线 */
uint8_t dht11_read(dht11_data_t *out);  /* 0=成功 / 1=无应答(超时) / 2=校验和错误 */

#endif /* __DHT11_H */
