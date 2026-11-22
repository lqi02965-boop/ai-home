# AI小智全屋智能

> 基于 STM32F103C8T6 + ESP8266 的全屋智能控制中枢。本地负责设备控制与传感采集，云端提供「小智」AI 交互。

<p>
  <img src="miniprogram/docs/accept-03-all-on.png" width="240" alt="小程序控制端 · 全部设备开启"/>
  <img src="miniprogram/docs/accept-02-curtain-moving.png" width="240" alt="窗帘动作中 · 状态实时回显"/>
</p>

**小程序控制端首版已完成**（模拟模式，可浏览器直接预览，已过自动化点击验收）。

| 阶段 | 状态 |
|---|---|
| 立项 / 选型 / 协议 v1 | ✅ 已完成 |
| 小程序控制端（F7）首版 | ✅ 模拟模式可用 |
| 硬件验证（M0） | ⏳ 未开始 |
| 固件主体（M1~M3） | ⏳ 未开始 |
| 摄像头（F6）/ 语音（F9） | ⏸ 暂缓，拟移交 ESP32-S3 |

---

## 功能清单

| 编号 | 模块 | 器件 | 状态 |
|---|---|---|---|
| F1 | 温湿度监测 | DHT11 | ⏳ |
| F2 | 灯光控制 ×4 | LED + 限流电阻 | ⏳ |
| F3 | 智能开窗 | SG90 舵机 | ⏳ |
| F4 | 智能窗帘 | 28BYJ-48 步进 + ULN2003 | 🟡 驱动已编，待上板 |
| F5 | 风扇控制 | L9110S + 直流风扇 | ⏳ |
| F6 | 门禁影像 | OV7670（裸模块） | ⏸ 暂缓，拟移交 ESP32-S3 |
| F7 | 控制端 | 微信小程序 | 🟡 首版（模拟模式） |
| F8 | 场景联动 | 软件 | 🟡 通风建议首版（温湿度→开窗+风扇建议，确认后一键执行） |
| F9 | 语音助手 | ESP32-S3 · 小智 AI 固件 | 📅 规划暂缓 |

详见[立项书 §2 功能范围](docs/立项书.md#2-功能范围已确认)。

---

## 技术选型

| 项目 | 选型 | 说明 |
|---|---|---|
| 主控 | STM32F103C8T6 | Cortex-M3 @72MHz，64KB Flash / 20KB SRAM，LQFP48 |
| 联网 | ESP8266-01S | UART + AT 指令；**只提供 TCP 透传，MQTT 报文由 MCU 组包** |
| 工具链 | Keil MDK5 + ST 标准库 V3.5 | 国内 F103 主流路线 |
| 通信协议 | MQTT 3.1.1（手写组包） | 主题 `aihome/cmd` / `aihome/state`，详见 [PROTOCOL.md](miniprogram/PROTOCOL.md) |
| 控制端 | 微信小程序 | 原生，传输层抽象为 `mock` / `cloud` 双模式 |
| AI 语音（规划） | ESP32-S3 + 小智固件 | 语音前端 + 摄像头挂载，暂缓 |

### 关键设计决策（有据可查）

- **不用 `AT+MQTT` 扩展指令**：复用植保项目实测方案（老固件 1.7.4 走 `AT+CIPSTART` TCP + 手工 MQTT 组包），不依赖 ESP8266 固件版本。见[立项书 §8](docs/立项书.md#8-风险与待定项)。
- **摄像头不在 STM32 上做**：裸 OV7670 无 FIFO、无 JPEG，20KB RAM 存不下整帧，串口是出口瓶颈。整块移交 ESP32-S3。
- **电源不用 AMS1117×2**：线性压差发热大，改 3A DC-DC 双路模块（3.3V/5V 各 3A），实现双 3.3V 隔离。

---

## 目录结构

```
ai-home/
├── README.md                  # 本文件：项目门面 + 进度
├── docs/立项书.md              # 核心文档：背景/架构/选型/里程碑/风险/引脚表
├── firmware/                  # Keil MDK5 工程（M1 里程碑创建）
│   └── README.md              #   规划的工程目录结构
├── miniprogram/               # 小程序控制端（首版已完成）
│   ├── pages/index/           #   仪表盘页：温湿度 + 4 灯 + 窗帘 + 风扇
│   ├── utils/link.js          #   传输层：mock 模拟设备 / cloud 适配位
│   ├── utils/config.js        #   连接模式与云端参数
│   ├── PROTOCOL.md            #   通信协议 v1 定稿
│   ├── preview.html           #   浏览器预览版（双击即开，同款 UI）
│   └── docs/                  #   验收截图 + 预览二维码
├── hardware/                  # 原理图 / PCB / BOM（占位）
└── tools/
    ├── mp-auto/               # 小程序自动化验收脚本（miniprogram-automator）
    └── check-readme.js        # 文档自检：图片/链接存在性 + 标题层级（node tools/check-readme.js）
```

> 提交前建议跑一次 `node tools/check-readme.js`，防止改文档时留下死链。

---

## 快速开始

### 小程序（立即可看）

**方式一 · 浏览器（无需任何工具）**

双击打开 [`miniprogram/preview.html`](miniprogram/preview.html) —— 与小程序同款 UI、同款模拟逻辑，直接点。

**方式二 · 微信开发者工具**

1. 导入项目，选择 `miniprogram/` 目录
2. AppID：`project.config.json` 内是真实 AppID；换成 `touristappid` 可走游客模式
   （⚠️ 游客模式**不能配合法域名**，M3 接云必须用真实 AppID）
3. 编译运行；真机预览扫码即可（模拟模式不依赖网络）

### 自动化验收

```powershell
cd tools/mp-auto
npm install
# 前置:微信开发者工具需开启「设置 → 安全 → CLI/HTTP 服务」
node final.js      # 幂等跑到终态并截图到 shots/
```

### 固件

待 M1 里程碑（Keil 工程模板跑通）后补充编译、烧录步骤。

---

## 里程碑

| 阶段 | 内容 | 状态 |
|---|---|---|
| M0 | 硬件验证：双路电源带载、ESP8266 峰值电流、DHT11 上拉实测 | ⏳ 未开始 |
| M1 | Keil 工程模板、点灯、串口打印 | 🟡 编译 0 Error 通过（`firmware/Project/stm32_driver.uvprojx`），待上板 |
| M2 | 外设逐个驱动（DHT11 / LED / 舵机 / 步进 / 风扇） | ⏳ 未开始 |
| M3 | ESP8266 + MQTT 联调、小程序接云 | ⏳ 未开始 |
| M4 | ~~摄像头专项~~ ⏸ 暂缓（移交 ESP32-S3） | ⏸ |
| M5 | 集成测试、稳定性验证 | ⏳ 未开始 |

详见[立项书 §7 里程碑](docs/立项书.md#7-里程碑)。

---

## 已知约束（重要，勿踩）

| 约束 | 说明 |
|---|---|
| **RAM 仅 20KB** | AT 缓冲 + 协议帧 + 状态机共用。禁用大型动态库，全部静态分配。 |
| **引脚表已做冲突校验** | v0.3 曾有 PB0~PB7 与 LED1~LED3 重复分配的 bug，v0.5 已拆成「当前配置 / 摄像头预留块」两张表。新增外设前必查[立项书 §9](docs/立项书.md#9-附录引脚分配v05已做冲突校验)。 |
| **PC13 驱动能力弱** | 上限约 2~3mA，LED4 限流必须用 **1kΩ**（220Ω 会超 2 倍）。 |
| **DHT11 精度 ±2℃** | 小数位恒为 0，UI 显示一位小数只是格式约定，不是真实精度。 |
| **MQTT 心跳在 MCU 侧** | ESP8266 只透传 TCP，keepalive / 重连 / 死链检测全部由 STM32 实现。 |

---

## 文档索引

| 文档 | 内容 |
|---|---|
| [立项书](docs/立项书.md) | 背景、功能范围、架构、选型、里程碑、风险、引脚分配 |
| [PROTOCOL.md](miniprogram/PROTOCOL.md) | 通信协议 v1：MQTT 主题、state 帧、cmd 帧 |
| [miniprogram/README.md](miniprogram/README.md) | 小程序端功能对照与接云步骤 |
| [firmware/README.md](firmware/README.md) | 固件工程目录规划 |
| [hardware/README.md](hardware/README.md) | 硬件资料存放约定 |

器件手册与例程地址登记在本地 Obsidian 硬件资料库 `D:\knowledge\硬件资料库\`。
