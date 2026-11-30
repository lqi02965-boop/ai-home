// 全局配置：小程序 -> 本机网关 -> 华为云 IoTDA 应用侧 HTTPS API
let local = {};
try { local = require('./cloud.local.js'); } catch (e) { /* 默认开发地址 */ }
module.exports = {
  // 仅显式设为 mock 才运行模拟器；cloud 失败不会回落 mock。
  linkMode: 'cloud',

  cloud: Object.assign({ baseUrl: 'http://127.0.0.1:8787', token: '', pollMs: 5000,
    // 本地 cloud.local.js 覆盖地址与受限网关令牌。
  }, local)
};
