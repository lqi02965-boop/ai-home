#ifndef _ESP8266_H
#define _ESP8266_H

#include "stm32f10x.h"

/* ============================================================
 * ESP8266 网络层(AT+CIPSEND=<len> API 模式,兼容 AT 固件 1.x)
 * 移植自植保项目实跑代码;改动:USART3(F407)→USART1(PA9/PA10, F103C8T6)
 *
 * 发送:每包 CIPSEND 指定长度,ESP 回 "SEND OK" 才算发出
 * 接收:服务器数据以 "+IPD,len:数据" 到达,中断状态机抽到独立缓冲,
 *       主循环按"空闲 >120ms"判据取整包(碎片/慢速到达都不怕)
 *
 * 接口:
 *   Net_Init(ssid, pass)          阻塞组网:WiFi→TCP→MQTT 登录→订阅(自动重试)
 *   Net_GetDownlink(&p,&len,&rid) 主循环轮询:1=有完整下行载荷和 request_id
 *   Net_CommandReply(rid,code)    回复 IoTDA 同步命令执行结果
 *   Net_Publish(json)             发布 IoTDA 属性 JSON 到 MQTT_TOPIC_PUB
 *   Net_Heartbeat()               PINGREQ 保活
 *   Net_PrintStats()              诊断统计
 * ============================================================ */

void Net_Init(const char *ssid, const char *pass);
uint8_t Net_GetDownlink(const char **payload, uint16_t *plen, const char **request_id);
uint8_t Net_CommandReply(const char *request_id, uint8_t result_code);
uint8_t Net_Publish(const char *json);
uint8_t Net_Heartbeat(void);
void Net_PrintStats(void);

#endif
