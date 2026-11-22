#ifndef _CONFIG_H
#define _CONFIG_H

/* ============================================================
 * 网络与业务参数总表(引脚在各驱动 .h 里)
 * 凭据(WiFi/MQTT 账号)在 secret_config.h —— 私有文件不进版本库,
 * 模板是 secret_config.example.h,换环境只动那一个文件
 * ============================================================ */
#include "secret_config.h"

/* ---------------- 网络总开关 ----------------
 * 0 = 本地驱动测试模式(不需要 ESP8266/WiFi,占位凭据即可编译)
 * 1 = 启用网络(M3):WiFi→TCP→MQTT;需先在 secret_config.h 填真实值
 * ---------------- */
#define NET_ENABLE  0

/* ---------------- MQTT 主题(PROTOCOL v1) ---------------- */
#define MQTT_TOPIC_PUB     "aihome/state"      /* 上行:设备状态帧 */
#define MQTT_TOPIC_SUB     "aihome/cmd"        /* 下行:控制指令 */

/* ---------------- MQTT 会话参数 ---------------- */
#define MQTT_KEEPALIVE_S     100               /* CONNECT keepalive(秒) */
#define HEARTBEAT_PERIOD_MS  30000             /* PINGREQ 周期(keepalive 的 1/3,保险) */
#define REPORT_PERIOD_MS     5000              /* 状态上报周期 */
#define LINK_FAIL_RECONNECT  3                 /* 连续失败 N 次整链重建(WiFi→TCP→MQTT) */

#endif
