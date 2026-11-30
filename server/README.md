# 全屋智能 IoTDA 应用网关

链路：微信小程序 → 本网关 → 华为云 IoTDA 应用侧 HTTPS API → ESP-01S / STM32。

使用 Node.js 18+，无第三方依赖。小程序每 5 秒查询设备状态和 `AIHome` 设备影子；七类命令转换为 IoTDA 同步命令，设备离线时拒绝下发，不缓存动作。只读取 reported 属性，desired 不冒充实际设备状态。

## 启动

1. 将 `config.example.json` 复制为 `config.local.json`，填入 IAM 配置、实例专属应用域名与目标设备 ID。
2. 在 `miniprogram/utils/cloud.local.js` 中配置 `baseUrl` 和同一个 `gatewayToken`，例如：

```js
module.exports = { baseUrl: 'http://电脑局域网IP:8787', token: '随机网关令牌', pollMs: 5000 };
```

3. 在仓库根执行 `node server/index.js`；本机调试可用 `127.0.0.1`，手机调试必须填写电脑局域网 IP 并将 `host` 配置为 `0.0.0.0`。
4. 开发者工具重新编译；真机通过「真机调试」验证，同一局域网并允许 Node 通过本地防火墙。HTTP/IP 地址用于开发调试，普通预览和发布版不能依赖开发工具的域名校验豁免。

本机已配置 `http://192.168.1.137:8787`。电脑 IP 改变时更新 `cloud.local.js`。

## 正式部署

将网关部署到有 HTTPS 域名的服务器，配置小程序 request 合法域名，替换 `baseUrl`，并将当前本地共享令牌升级为微信用户登录鉴权。当前令牌授予单台测试设备的查询和控制权限，只适合自用开发联调，不作为多用户发布方案。

IAM 密码只在服务端 `config.local.json`；小程序不包含华为 IAM 密码、Device Secret 或 MQTT Password。两个 local 配置文件均已 Git 忽略。不要将 local 配置复制进 README。

## 验证

```powershell
node --test server/test.js
# 先在微信开发者工具开启自动化 9420，再执行只读页面验收：
node tools/mp-auto/cloud-check.js
```

2026-11-25：6 项测试通过；真实 IoTDA 查询 HTTP 200；真实小程序页面 cloud/connected=true；设备 `INACTIVE`、无 reported 属性。硬件上线后的属性和执行器闭环仍待验证。

## 接口

两个接口都要求 `Authorization: Bearer <gatewayToken>`，不接收外部传入的设备 ID。

- `GET /api/state`：在线状态、最近 reported 时间、UI 状态帧，无上报时 state=null。
- `POST /api/commands`：协议 v1.1 指令，例如 `{ "t": "led", "room": "living", "v": 1 }`。

官方参考：[查询影子](https://support.huaweicloud.com/intl/zh-cn/api-iothub/iot_06_v5_0079.html)、[同步命令](https://support.huaweicloud.com/api-iothub/iot_06_v5_0038.html)。
