#ifndef _SECRET_CONFIG_H
#define _SECRET_CONFIG_H
/* ============================================================
 * secret_config.h 的【模板】—— 本文件进仓库,只有占位符。
 *
 * 【怎么用】
 *   复制一份去掉 .example 得到 secret_config.h,填入自己的值。
 *   secret_config.h 已被 .gitignore 忽略,不会被提交。
 *   源码只 #include "secret_config.h"(见 config.h),换环境只动这一个文件。
 *
 * 【平台适配】
 *   MQTT_BROKER/PORT 按所选云平台填:
 *     巴法云:  bemfa.com,MQTT 端口见其文档;clientId 通常=主题名
 *     OneNET:  平台提供的 MQTT 接入地址
 *     自建:    EMQX/Mosquitto 地址
 *   MQTT_USERNAME/PASSWORD 无认证要求的平台留空 ""(组包层会自动省略字段)
 * ============================================================ */

/* ---------------- WiFi(必须 2.4G,ESP-01S 不支持 5G) ---------------- */
#define WIFI_SSID          "your-wifi-ssid"
#define WIFI_PASS          "your-wifi-password"

/* ---------------- MQTT 接入 ---------------- */
#define MQTT_BROKER        "broker-address"      /* 域名或 IP */
#define MQTT_PORT          1883                  /* 非TLS 1883 / TLS 8883(固件1=TCP) */
#define MQTT_CLIENT_ID     "aihome-001"          /* 客户端 ID(平台内唯一) */
#define MQTT_USERNAME      ""                    /* 平台要求则填,否则留空 */
#define MQTT_PASSWORD      ""                    /* 平台要求则填,否则留空 */

#endif
