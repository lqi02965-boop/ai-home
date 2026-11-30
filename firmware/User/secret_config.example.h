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
 * 【华为云 IoTDA】
 *   MQTT_BROKER:实例“接入信息”中的设备 MQTT 地址,非 TLS 端口 1883。
 *   MQTT_USERNAME:注册设备后得到的 device_id。
 *   MQTT_CLIENT_ID:<device_id>_0_0_<UTC时间戳YYYYMMDDHH>。
 *   MQTT_PASSWORD:HMAC-SHA256(key=时间戳,data=设备密钥)的 64 位十六进制值。
 *   密码签名类型 0 表示平台不校验时间戳时效,但时间戳字段仍必须存在。
 * ============================================================ */

/* ---------------- WiFi(必须 2.4G,ESP-01S 不支持 5G) ---------------- */
#define WIFI_SSID          "your-wifi-ssid"
#define WIFI_PASS          "your-wifi-password"

/* ---------------- MQTT 接入 ---------------- */
#define MQTT_BROKER        "YOUR_INSTANCE.iotda-device.REGION.myhuaweicloud.com"
#define MQTT_PORT          1883                  /* 当前固件为普通 TCP,不支持 MQTTS 8883 */
#define MQTT_CLIENT_ID     "device-id_0_0_YYYYMMDDHH"
#define MQTT_USERNAME      "device-id"
#define MQTT_PASSWORD      "your-mqtt-password"

#endif
