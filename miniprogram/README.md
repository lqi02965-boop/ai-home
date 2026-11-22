# AI小智全屋智能 · 小程序端

首版(v0.1):**模拟模式**——内置本地模拟设备,全部控件可操作,温湿度自动缓变;
云端链路留好适配位,M3 云平台定稿后填配置即接。

## 快速查看

**方式一(最快):** 双击 `preview.html` 用浏览器打开——同款 UI、同款模拟逻辑,直接点。

**方式二(真机/开发者工具):**
1. 打开「微信开发者工具」→ 导入项目 → 选择本目录(`miniprogram/`)
2. **AppID 用你自己的**:`project.config.json` 里当前是开发者真实 AppID(`wx05ad83be4a69e41d`),
   **不是** 游客模式。要在别人机器上跑、或不想暴露自己的 AppID,把该字段改成
   `"touristappid"`(游客模式,可预览,但**不能配置 request/socket 合法域名**)
3. 编译运行;真机预览扫码即可(模拟模式不依赖网络)

> ⚠️ 这个区别在 M3 接云时是关键:**游客模式配不了合法域名**,云端链路必须用真实 AppID
> (个人主体小程序即可,需在「开发管理 → 服务器域名」加 socket/request 白名单)。

## 功能对照

| 控件 | 对应设备 | 说明 |
|------|----------|------|
| 温/湿度两张卡 | DHT11(F1) | 模拟模式 3s 缓变;真实数据走 state 帧周期上报 |
| 灯光 ×4 | LED(客厅/厨房/浴室/卧室,F2) | 点卡片开关 |
| 开窗 · 舵机 | SG90(F3) | 开/关,2s 动画 |
| 窗帘 · 步进 | 28BYJ-48(F4) | 开帘/暂停/关帘,进度条 |
| 风扇 | L9110S(F5) | 开关 + 换向 + 转速滑条 0~100(PWM 占空比),叶片动画速度随转速 |
| 通风建议 | 开窗(F3) + 风扇(F5) 联动 | 按温湿度五档建议是否开窗+风扇转速,点「一键执行」自动下发指令(F8 首片,阈值见 utils/advisor.js) |
| 门禁影像 | OV7670(F6) | 占位卡,规划中(挂 ESP32-S3) |

## 接云端(M3 时做)

1. `utils/config.js`:`linkMode: 'cloud'`,填 `wssUrl/username/password`(巴法云/OneNET/自建 EMQX 任一)
2. `utils/link.js` 的 cloud 分支:按 TODO 实现 `wx.connectSocket` + MQTT over WSS(CONNECT→SUBSCRIBE state→PUBLISH cmd)
3. STM32 侧按 [PROTOCOL.md](PROTOCOL.md) 实现收发(组包参考植保 mqtt.c)

## 文件结构

```
miniprogram/
├── app.js / app.json / app.wxss    # 应用骨架
├── pages/index/                    # 首页(唯一页,仪表盘)
├── utils/config.js                 # 连接模式与云端参数
├── utils/link.js                   # 传输层:mock 模拟设备 + cloud 适配位
├── utils/advisor.js                # 通风建议器(F8 首片):温湿度 → 开窗/风扇建议,纯函数
├── PROTOCOL.md                     # 通信协议 v1.1(小程序↔云端↔STM32)
└── preview.html                    # 浏览器预览版(与小程序同款逻辑)
```
