#ifndef _CONFIG_H
#define _CONFIG_H

/* ============================================================
 * 网络与业务参数总表(引脚在各驱动 .h 里)
 * 凭据(WiFi/MQTT 账号)在 secret_config.h —— 私有文件不进版本库,
 * 模板是 secret_config.example.h,换环境只动那一个文件
 * ============================================================ */

/* ---------------- 网络总开关 ----------------
 * 0 = 不启动网络(不需要 ESP8266/WiFi,无需私有凭据)
 * 1 = 启用网络(M3):WiFi→TCP→MQTT;需先在 secret_config.h 填真实值
 * ---------------- */
#ifndef NET_ENABLE
#define NET_ENABLE  0
#endif

/* ST-Link/SWD 本地桌面控制，不是 USB 虚拟串口。与云端模式互斥。 */
#ifndef DESKTOP_CONTROL_ENABLE
#define DESKTOP_CONTROL_ENABLE  1
#endif
#ifndef DRIVER_DEMO_ENABLE
#define DRIVER_DEMO_ENABLE  0
#endif
#if DESKTOP_CONTROL_ENABLE && (NET_ENABLE || DRIVER_DEMO_ENABLE)
#error Desktop control requires NET_ENABLE=0 and DRIVER_DEMO_ENABLE=0
#endif
#if NET_ENABLE
#include "secret_config.h"
#endif

/* ---------------- 华为云 IoTDA MQTT 主题 ----------------
 * MQTT_USERNAME 即 IoTDA 设备 ID,相邻字符串常量由编译器自动拼接。
 * 上报载荷使用 services/service_id/properties 结构;下行兼容 IoTDA command_name
 * 与旧版 PROTOCOL v1 的 t 字段,便于本地调试和逐步迁移。
 * ---------------- */
#define IOTDA_SERVICE_ID   "AIHome"
#define MQTT_TOPIC_PUB     "$oc/devices/" MQTT_USERNAME "/sys/properties/report"
#define MQTT_TOPIC_SUB     "$oc/devices/" MQTT_USERNAME "/sys/commands/#"

/* ---------------- MQTT 会话参数 ---------------- */
#define MQTT_KEEPALIVE_S     100               /* CONNECT keepalive(秒) */
#define HEARTBEAT_PERIOD_MS  30000             /* PINGREQ 周期(keepalive 的 1/3,保险) */
#define REPORT_PERIOD_MS     5000              /* 状态上报周期 */
#define LINK_FAIL_RECONNECT  3                 /* 连续失败 N 次整链重建(WiFi→TCP→MQTT) */

#endif
