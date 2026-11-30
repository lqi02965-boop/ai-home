# AI小智 · 全屋智能控制系统

基于 STM32F103、ESP-01S 和微信小程序的智能家居实验项目，支持温湿度监测、四路灯光、开窗、窗帘及风扇控制。当前以 **Python 桌面程序 + ST-Link SWD 离线联调**为主，保留华为云 IoTDA 和小程序接入代码。

> 状态更新：2026-11-30。代码实现、软件测试和实机验收分别记录，不将“编译通过”当作“全部外设验收通过”。最新本地协议为 **v4**；本次整理不自动烧录、复位或驱动外设。

## 功能与完成情况

| 模块 | 已实现 | 待完成 / 验收边界 |
|---|---|---|
| 温湿度 | DHT11 周期读取、有效性/旧值标记、桌面显示 | 用户已反馈实机正常；同时带载稳定性、云端上报闭环待验 |
| 灯光 ×4 | 客厅/厨房/浴室/卧室独立开关与状态回读 | 完整逐路实机验收待补 |
| 开窗舵机 | 360°连续旋转、限时正反转、停止、交替限制、人工基准、独立时长校准 | 默认开450ms/关500ms为试调值；中位、偏移和实际行程待校准，无角度/到位反馈 |
| 智能窗帘 | 半步八拍、开/关/暂停续走、10～100%速度档位，默认50% | 软件步数估算位置；实际行程、负载和失步待验，无限位反馈 |
| 风扇 | 开关、正反转、0～100% PWM及状态回读 | 实机带载验收待补，无转速反馈 |
| 桌面控制端 | Python/Tkinter GUI、命令确认、状态回读、心跳与版本校验、统一停止 | 最新v4整体硬件回归待验 |
| 小程序 | 控制页面、模拟预览、cloud适配、通风建议及确认后执行 | 手机→网关→云→真实设备的完整闭环未完成 |
| Node.js应用网关 | IAM鉴权、设备影子查询、命令校验/转换、离线阻断 | 电脑侧真实查询曾通过；手机可达性、设备在线动作闭环待验 |
| ESP / MQTT | AT串口、手工MQTT组包、IoTDA属性/命令适配 | 实物稳定联网未打通；旧云端开窗接口尚未适配360°舵机 |
| 摄像头 / 小智语音 | 方案与资料 | 暂缓，拟另行使用ESP32-S3，尚未实现 |

### 界面展示

下图为小程序首版**模拟模式**的界面验收截图，并非全部设备真实在线的证明。

<p>
  <img src="miniprogram/docs/accept-03-all-on.png" width="240" alt="小程序模拟模式：设备控制界面"/>
  <img src="miniprogram/docs/accept-02-curtain-moving.png" width="240" alt="小程序模拟模式：窗帘动作界面"/>
</p>

## 系统架构

### 当前主要使用：桌面离线控制

```text
Python GUI
    ↕ 命令、确认、状态
OpenOCD → ST-Link V2 → SWD SRAM邮箱
    ↕
STM32
    ├─ DHT11 温湿度
    ├─ LED ×4
    ├─ 360°舵机开窗
    ├─ ULN2003 + 28BYJ-48 窗帘
    └─ L9110S + 直流风扇
```

这条链路不依赖USB转串口、ESP、手机或互联网。普通ST-Link V2不是虚拟串口，本程序不选择COM口、不设置串口波特率。桌面端通过邮箱请求固件执行动作，**不直接盲写GPIO寄存器**。

### 保留的云端路线

```text
微信小程序 → Node.js应用网关 → 华为云IoTDA
                                   ↕ MQTT / TCP
                              ESP-01S ↔ UART ↔ STM32
```

ESP负责Wi-Fi与TCP收发，STM32负责MQTT组包/解析及设备控制。应用网关是后端软件，不是路由器，也不直接连接GPIO。

当前默认启用桌面模式，关闭网络与自动演示；云端和桌面模式互斥。公网部署、用户登录与断网局域网直连暂不在本轮实现范围。

## 硬件与引脚

| 器件 | STM32引脚 | 用途 |
|---|---|---|
| 客厅 / 厨房 / 浴室 / 卧室LED | PB5 / PB6 / PB7 / PB8 | 同侧连续，低电平点亮，每灯独立限流 |
| DHT11 | PB10 | 单总线，DATA上拉至传感器同一3.3V电源 |
| 360°连续旋转舵机 | PA6 / TIM3_CH1 | 50Hz，方向/时间控制，不是角度定位 |
| ULN2003 IN1～IN4 | PB12 / PB13 / PB14 / PB15 | 28BYJ-48半步八拍 |
| L9110S AIA / AIB | PA0 / PA1 | TIM2 PWM与方向 |
| ESP-01S RX / TX | PA9 TX / PA10 RX | USART1，交叉连接 |
| 调试输出 | PA2 | USART2 TX，115200；现有实现仅发送 |
| ST-Link SWDIO / SWCLK | PA13 / PA14 | 下载与桌面SWD控制，保持共地 |

完整电源、引脚方向及三面包板布局见 [整机接线图](docs/整机接线图.md)。按实物照片识别：USB朝右、SWD朝左；以丝印脚名为准，不按照片中的空间相邻推断导通。

### 安全边界

- 外部LED必须每路串联限流电阻，不得直接将电源与GPIO跨接；当前实验接法见接线文档。
- ESP-01S使用稳定3.3V；舵机、步进、风扇采用适当的独立电源并与MCU共地。
- 不并联两路稳压器的3.3V输出；主板独立供电时避免与ST-Link电源输出冲突。
- 先固定或拆离机械负载，低风险空载验方向、中位与行程，再整机带载。
- 软件停止不是断电急停。CPU暂停/故障时不能保证超时保护执行，必要时切断外设电源。
- 360°舵机没有位置反馈；窗帘位置也只是步数估算，不能据此认定机构到位。

## 快速开始

### 1. 编译并烧录STM32

工具链：Keil MDK5 / Arm Compiler 6（本机验证V6.16）、STM32标准库、ST-Link。

打开 [Keil工程](firmware/Project/stm32_driver.uvprojx)，当前 [config.h](firmware/User/config.h) 默认：

```c
NET_ENABLE = 0
DESKTOP_CONTROL_ENABLE = 1
DRIVER_DEMO_ENABLE = 0
```

桌面模式不需要真实Wi-Fi或云端凭据。构建后由操作者核对接线并烧录；退出调试，必要时按板上RESET，等待约2秒再连接桌面程序。

**GUI、HEX与map须为同一版本。** 编译产物与map不入Git，需要在自己的环境构建生成；代码已写入Flash不等于程序已正常运行。

### 2. 启动Python桌面控制台

需要Python 3.10+（含tkinter）及完整OpenOCD 0.12安装包（含stlink.cfg、stm32f1x.cfg）。Python端仅用标准库，无需pip安装依赖。

在仓库根目录运行：

```powershell
python desktop/app.py
```

也可使用 [启动脚本](desktop/start.ps1)。选择本机OpenOCD和本次构建的map，退出其他占用ST-Link的调试会话后点击连接。程序不会自动烧录、复位或开始转动电机。

- 舵机：先建立实际关窗基准，再确认起点；之后开/关交替。默认450/500ms只是试调值，手动停止后须重新确认基准。
- 窗帘：手动解锁电机按钮，选择10～100%档位后点“应用窗帘速度”；仅设速不启动，可运行中调速，暂停保留步数。
- 正常退出主动停机；心跳丢失超过3秒触发固件保护。超时保护不取代物理断电措施。

详细操作、协议版本及验收流程见 [桌面控制台说明](desktop/README.md)。

### 3. 小程序与云端（保留，非当前默认）

- 浏览器打开 [preview.html](miniprogram/preview.html) 查看独立模拟演示。
- 微信开发者工具导入 [miniprogram](miniprogram/README.md)。小程序代码默认cloud，模拟测试需显式改为mock；cloud失败不会自动回落模拟数据。
- Node.js 18+运行 `node server/index.js` 启动 [应用网关](server/README.md)，需先创建自己的本地私密配置。
- 当前360°舵机不能直接切回旧云端角度接口。恢复云端前须改造相应业务和阻塞联网逻辑，不能仅改一个开关就做带载测试。

## 代码目录

```text
ai-home/
├── desktop/                # Python GUI、SWD传输、v4邮箱协议与回归测试
├── firmware/
│   ├── Driver/             # 外设驱动、desktop_control、window_motion
│   ├── User/               # main.c、模式开关与私密配置模板
│   ├── Project/            # Keil工程；Objects/Listings构建产物不入库
│   └── tests/              # 舵机/步进真实C代码的宿主测试与GPIO桩
├── miniprogram/            # 微信小程序、mock/cloud适配、浏览器模拟预览
├── server/                 # Node.js IoTDA应用网关及测试
├── tools/
│   ├── loopback/           # 历史SWD/UART硬件排查脚本
│   ├── mp-auto/            # 小程序自动检查；真实控制与模拟验收分离
│   ├── secret-audit.py     # 暂存区与Git历史的敏感内容辅助审计
│   └── check-readme.js     # 文档链接与标题检查
├── docs/                   # 接线、立项、联调与排错记录
└── hardware/               # 硬件资料目录约定
```

历史诊断脚本中部分包含固定RAM地址、寄存器修改或暂停操作，**不能不核版本直接运行**；它们不是当前桌面协议的替代入口。

## 测试与验证

在仓库根目录执行：

```powershell
python -m unittest discover -s desktop -p "test_*.py" -v
node --test server/test.js
node tools/check-readme.js
python tools/secret-audit.py --history
```

2026-11-30备份前验证：

| 检查 | 结果 |
|---|---|
| 桌面/协议/GUI/固件宿主测试 | 24项通过 |
| 网关单元测试 | 6项通过 |
| README资源检查 | 通过 |
| Keil完整构建 | 0 Error / 12 Warning |
| Program Size | Code5918 / RO386 / RW20 / ZI2252字节 |

GUI测试需要可用桌面；OpenOCD测试不初始化适配器，C宿主测试使用模拟GPIO，不驱动真实执行器。构建警告主要来自标准库等，未宣称零警告。

这些结果**不是最新v4实机验收报告**。用户已反馈全部接线完成、DHT11可用；舵机偏移校准、窗帘调速/行程、风扇带载、断连保护和整体长期运行仍需验收。历史联调结论按当时的证据边界阅读，不能把猜测当作确定硬件故障。

## 密钥与公开仓库约定

只提交无敏感值的模板，不提交真实配置：

- 固件：复制 `firmware/User/secret_config.example.h` 为 `secret_config.h`，仅联网模式才需要填入自己的值。
- 网关：复制 `server/config.example.json` 为 `config.local.json`，填写自己的IAM与设备配置。
- 小程序：本地云网关地址与令牌放在 `miniprogram/utils/cloud.local.js`。
- 真实Wi-Fi密码、MQTT密码、设备密钥、IAM密码及网关令牌不得写入README、截图、日志或提交历史。

上述local配置、构建产物、缓存及日志已由.gitignore排除；**ignore不会删除已有Git历史中的秘密**。提交和推送前需检查暂存区及历史，`secret-audit.py`只做辅助规则扫描，不能保证发现所有敏感信息。不要使用`git add -f`绕过私密配置规则。

当前网关的共享令牌仅用于自用联调，不是正式多用户权限系统。设备目前使用普通TCP/MQTT测试链路，尚未完成TLS设备侧接入与公网发布安全方案。

## Git备份流程

后续每完成一项独立代码改动，先检查差异和测试，再进行本地提交；需要远程备份时同步到GitHub，并确认远端提交与本地一致。只暂存本次任务文件，不使用强制推送覆盖历史，也不将其他工作文件、私密库或报告临时文件混入代码提交。

```powershell
git status
git diff
# 明确选择本次需要备份的代码/文档
git add <本次文件>
git diff --cached --check
python tools/secret-audit.py --history
git commit -m "描述本次变更"
git push
```

## 后续任务

- 完成最新v4实机回归，记录舵机中位、往返偏移和步进行程/负载条件。
- 收敛命令枚举、版本管理、错误处理和桌面状态，补并发/复位测试。
- 评估步进加减速、限位反馈、参数持久化，再决定实现范围。
- 后续继续ESP联网、小程序访问网关与IoTDA设备闭环，以及旧云端接口/边界问题。
- 摄像头、语音、公网部署和用户体系暂缓，不在本次备份中宣称已实现。

## 文档入口

- [桌面离线控制与校准](desktop/README.md)
- [整机接线与供电](docs/整机接线图.md)
- [立项与历史架构](docs/立项书.md)
- [小程序说明](miniprogram/README.md)
- [应用网关说明](server/README.md)
- [小程序通信协议](miniprogram/PROTOCOL.md)
- [历史串口回环证据](docs/串口回环验证.md)

公开展示不等于已授予统一开源许可；本仓库暂未指定统一LICENSE，第三方库与示例仍遵守其原有许可和版权声明。
