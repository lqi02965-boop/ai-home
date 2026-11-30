# 通信协议 v1(小程序 ↔ 云端 ↔ STM32)

> 立项书 §5 约定"统一键值/JSON 帧、上下行同构",本文为其 v1 定稿。
> 本文的 state/cmd 为业务对象。2026-11-25：小程序以 HTTP 调应用网关，网关读取 IoTDA shadow 并下发同步 commands；设备侧使用 IoTDA `$oc/devices/{device_id}/sys/...` Topic。下述 `aihome/cmd` / `aihome/state` 名称保留为最初协议的历史说明。

## 一、上行状态帧(`aihome/state`,设备 → 云端 → 小程序)

触发:**周期 5s**(对齐植保 REPORT_PERIOD)+ **指令回执**(执行后立即发一帧)。

```json
{
  "temp": 25.6,
  "humi": 58,
  "led":   { "living": 1, "kitchen": 0, "bath": 0, "bed": 1 },
  "window":  { "state": "closed", "pos": 0 },
  "curtain": { "state": "moving", "pos": 36 },
  "fan":     { "on": 1, "dir": 1, "speed": 70 }
}
```

| 字段 | 类型 | 说明 |
|------|------|------|
| temp | float×10? | 温度 ℃;C8T6 带宽允许则一位小数,DHT11 实际整数,约定 **保留 1 位小数**(DHT11 小数位恒 0) |
| humi | int | 湿度 %RH 整数 |
| led.* | 0/1 | 四路灯:living 客厅 / kitchen 厨房 / bath 浴室 / bed 卧室 |
| window.state | string | `open` 已开 / `closed` 已关 / `moving` 动作中(舵机转动约 2s) |
| window.pos | 0-100 | 窗开度百分比(舵机臂等效位置) |
| curtain.state | string | `open` / `closed` / `moving` / `stopped`(暂停) |
| curtain.pos | 0-100 | 帘位置百分比(步进累计行程换算) |
| fan.on | 0/1 | 风扇开关 |
| fan.dir | 0/1 | 1=正转 0=反转(L9110S IA/IB 相位) |
| fan.speed | 0-100 | 转速,即 PWM 占空比(%);speed=0 视为停转(on 同步为 0) |

## 二、下行指令帧(`aihome/cmd`,小程序 → 云端 → 设备)

一帧一条指令,设备执行后回一帧 state(即回执):

| 指令 | 帧 | 语义 |
|------|-----|------|
| 灯 | `{"t":"led","room":"living","v":1}` | room ∈ living/kitchen/bath/bed,v 0/1 |
| 开窗 | `{"t":"window","v":"open"}` | 舵机转至开位 |
| 关窗 | `{"t":"window","v":"close"}` | 舵机转至关位 |
| 开帘 | `{"t":"curtain","v":"open"}` | 步进正转至 100% |
| 关帘 | `{"t":"curtain","v":"close"}` | 步进反转至 0% |
| 暂停 | `{"t":"curtain","v":"stop"}` | 停在当前位置(state→stopped) |
| 风扇 | `{"t":"fan","v":1}` | 开/关(保持当前 speed;speed 为 0 时页面端默认给 60) |
| 换向 | `{"t":"fan_dir","v":0}` | 0=反转 1=正转 |
| 调速 | `{"t":"fan_speed","v":70}` | v 0~100 PWM 占空比;v=0 即关闭(on 同步 0),v>0 自动开机 |
| 索报 | `{"t":"report"}` | 请求立即上报一帧 state |

## 三、STM32 侧实现要点(M2/M3 对照)

- USART1 收到指令帧 → 解析 `t` 字段分发到对应驱动 → 执行完发一帧 state
- 风扇调速:固件侧 `PWM 占空比 = fan.on ? fan.speed : 0`(L9110S AIA=PA0 TIM2_CH1 20kHz,AIB 只管方向),`fan_speed` 指令直接写占空比即可
- pos 换算:步进按"步数→百分比"线性映射(28BYJ-48 全程步数在 config 定);窗按舵机 PWM 角度映射 0/100 两态 + moving 过渡
- 透传链路:ESP8266 `AT+CIPSEND=<len>`(见硬件资料库 ESP8266-01S 条目),组包层参考植保 mqtt.c

## 四、版本

| 版本 | 日期 | 变更 |
|------|------|------|
| v1 | 2026-11-14 | 首版定稿:字段、主题、状态机、回执约定 |
| v1.1 | 2026-11-22 | 风扇增加转速:`fan.speed` 0~100(state)、`fan_speed` 指令(cmd);0% 即停转,对齐固件 v0.7 风扇 PWM |
