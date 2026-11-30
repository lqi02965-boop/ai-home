// 首页:全设备控制 + 温湿度显示
// 数据源:utils/link.js(mock 模拟 / cloud 预留),状态帧与 PROTOCOL.md v1 同构
const link = require('../../utils/link.js');
const advisor = require('../../utils/advisor.js');

const LED_NAMES = { living: '客厅', kitchen: '厨房', bath: '浴室', bed: '卧室' };
const WIN_TEXT = { open: '已开', closed: '已关', moving: '动作中…' };
const CURTAIN_TEXT = { open: '已开', closed: '已关', moving: '动作中…', stopped: '已暂停' };

Page({
  data: {
    linkMode: 'cloud',
    connection: { connected: false, online: false, text: '连接华为云中…', error: '' },
    temp: '--',
    humi: '--',
    leds: ['living', 'kitchen', 'bath', 'bed'].map(room => ({ room, name: LED_NAMES[room], on: false })),
    window: { state: 'closed', pos: 0 },
    curtain: { state: 'closed', pos: 0 },
    windowText: '--',
    curtainText: '--',
    fan: { on: 0, dir: 1, speed: 60 },
    advisor: { level: 'none', icon: '🛰', title: '--', detail: '', action: null }
  },

  onLoad() {
    const info = link.init(s => this.applyState(s), connection => this.setData({ connection }));
    this.setData({ linkMode: info.mode });
    if (info.state) this.applyState(info.state);
  },

  // 页面销毁时清理模拟器定时器,避免离开页面后仍在跑
  onUnload() {
    link.destroy();
  },

  // 状态帧 → 页面数据
  applyState(s) {
    this.setData({
      temp: s.temp == null ? '--' : Number(s.temp).toFixed(1),
      humi: s.humi == null ? '--' : Math.round(s.humi),
      leds: ['living', 'kitchen', 'bath', 'bed'].map(r => ({
        room: r, name: LED_NAMES[r], on: !!s.led[r]
      })),
      window: s.window,
      curtain: s.curtain,
      windowText: WIN_TEXT[s.window.state] || '--',
      curtainText: CURTAIN_TEXT[s.curtain.state] || '--',
      fan: s.fan,
      advisor: advisor.advise(s.temp, s.humi, s.window.state)
    });
  },

  async sendCommand(cmd) {
    const result = await link.send(cmd);
    if (!result.ok) {
      const messages = { DEVICE_OFFLINE: '设备未在线，请先上电联网', NETWORK_ERROR: '无法连接网关，请检查服务与网络',
        UNAUTHORIZED: '网关认证失败，请检查本机配置' };
      wx.showToast({ title: messages[result.err] || ('命令失败：' + result.err), icon: 'none' });
    }
    return result.ok;
  },

  // 通风建议:确认后一键执行(开窗[若未开] + 风扇建议转速)
  // 连发两条现有协议指令,回执帧自动刷新 UI,无需额外状态
  async onVentApply() {
    const a = this.data.advisor.action;
    if (!a) return;
    if (a.openWindow && !await this.sendCommand({ t: 'window', v: 'open' })) return;
    await this.sendCommand({ t: 'fan_speed', v: a.fanSpeed });
  },

  // 灯:点卡片切换
  onLed(e) {
    const room = e.currentTarget.dataset.room;
    const cur = this.data.leds.find(l => l.room === room);
    this.sendCommand({ t: 'led', room, v: cur && cur.on ? 0 : 1 });
  },

  // 窗:开/关(舵机)
  onWin(e) {
    this.sendCommand({ t: 'window', v: e.currentTarget.dataset.v });
  },

  // 窗帘:开/停/关(步进)
  onCurtain(e) {
    this.sendCommand({ t: 'curtain', v: e.currentTarget.dataset.v });
  },

  // 风扇开关
  onFan(e) {
    this.sendCommand({ t: 'fan', v: e.detail.value ? 1 : 0 });
  },

  // 风扇换向(L9110S IA/IB 反相)
  onFanDir() {
    this.sendCommand({ t: 'fan_dir', v: this.data.fan.dir ? 0 : 1 });
  },

  // 风扇转速 0~100(松手时 bindchange 才触发,天然防刷屏,无需防抖)
  // 0 视为关闭;非 0 自动开机,回执帧会把 on/speed 一起带回来刷新 UI
  onFanSpeed(e) {
    this.sendCommand({ t: 'fan_speed', v: e.detail.value });
  }
});
