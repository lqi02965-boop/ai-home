#ifndef _MQTT_H
#define _MQTT_H

#include "stm32f10x.h"

/* ============================================================
 * MQTT 3.1.1 报文手工组包(平台无关;发送由网络层 AT+CIPSEND 完成)
 * 移植自植保项目实跑代码;凭据/保活参数来自 config.h(secret_config.h)
 *
 * 认证说明:
 *   MQTT_USERNAME/MQTT_PASSWORD 为空("")时,CONNECT 自动省略对应字段
 *   (兼容巴法云等免认证平台;华为云则按控制台三元组规则填)
 * ============================================================ */

uint16_t MQTT_BuildConnect(uint8_t *buf);
uint16_t MQTT_BuildSubscribe(uint8_t *buf, uint8_t msg_id, const char *topic);
uint16_t MQTT_BuildPublish(uint8_t *buf, const char *topic, const char *json);
uint16_t MQTT_BuildPing(uint8_t *buf);

#endif
