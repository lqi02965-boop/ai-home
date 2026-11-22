// ============================================================
// 传输层抽象:页面只认 init(onState) / send(cmd),不关心底层
//  - mock : 本地模拟设备(状态自持、温湿度缓变、窗/帘位置动画)
//  - cloud: 预留 MQTT over WebSocket 适配位(M3 云平台定后实现)
// 协议见 miniprogram/PROTOCOL.md(v1)
// ============================================================
const config = require('./config.js');

function emitter() {
  const ls = {};
  return {
    on(e, f) { (ls[e] = ls[e] || []).push(f); },
    emit(e, d) { (ls[e] || []).forEach(f => f(d)); }
  };
}

// ---------- 模拟设备状态(与 PROTOCOL.md v1 的 state 帧同构) ----------
const state = {
  temp: 25.6,
  humi: 58,
  led: { living: 1, kitchen: 0, bath: 0, bed: 1 },   // 客厅/厨房/浴室/卧室
  window: { state: 'closed', pos: 0, target: 0 },    // state: open|closed|moving
  curtain: { state: 'closed', pos: 0, target: 0 },   // state: open|closed|moving|stopped
  fan: { on: 0, dir: 1, speed: 60 }                  // dir: 1=正转 0=反转; speed: 0~100 PWM 占空比
};

function snapshot() {
  const s = JSON.parse(JSON.stringify(state));
  // target 是模拟器内部字段,不属于 PROTOCOL v1 的 state 帧,不对外暴露
  delete s.window.target;
  delete s.curtain.target;
  return s;
}

// ---------- mock 设备 ----------
const timers = [];   // 页面销毁时统一清理,避免定时器在 onUnload 后继续跑

function mockRun(ev) {
  // 温湿度缓变,3s 一跳
  timers.push(setInterval(() => {
    state.temp = Math.round((state.temp + (Math.random() - 0.5) * 0.2) * 10) / 10;
    state.humi = Math.min(80, Math.max(30,
      Math.round(state.humi + (Math.random() - 0.5) * 1.4)));
    ev.emit('state', snapshot());
  }, 3000));

  // 窗/帘位置动画:200ms 一格,帘 3%/格(全程约 7s),窗 10%/格(约 2s,舵机快)
  const mover = (key, step) => timers.push(setInterval(() => {
    const s = state[key];
    if (s.state !== 'moving') return;
    const dir = s.target > s.pos ? 1 : -1;
    s.pos += dir * step;
    // 过冲即收敛到 target(step 大于剩余距离时不能靠 === 判等)
    if (dir > 0 ? s.pos >= s.target : s.pos <= s.target) {
      s.pos = s.target;
      s.state = s.pos >= 100 ? 'open' : 'closed';
    }
    ev.emit('state', snapshot());
  }, 200));
  mover('window', 10);
  mover('curtain', 3);
}

// 清理:页面 onUnload 时调用,避免定时器在页面销毁后继续跑
function destroy() {
  while (timers.length) clearInterval(timers.pop());
  handlers = null;
}

// ---------- 对外接口 ----------
let mode = 'mock';
let handlers = null;

function init(onState) {
  // 重复 init(页面重建)先清掉旧定时器,避免多份动画并行
  destroy();

  const ev = emitter();
  ev.on('state', onState);

  if (config.linkMode === 'cloud' && config.cloud.wssUrl) {
    // TODO(M3): wx.connectSocket + MQTT over WSS
    //   1. CONNECT(config.cloud.username/password/clientId)
    //   2. SUBSCRIBE(stateTopic)
    //   3. onMessage: 解析 state 帧 → ev.emit('state', 帧)
    //   4. send(): PUBLISH(cmdTopic, JSON.stringify(cmd))
    console.warn('[link] cloud 适配位未实现,回落 mock');
  }
  mode = 'mock';
  handlers = ev;
  mockRun(ev);
  return { mode, state: snapshot() };
}

// 下行指令(PROTOCOL.md v1)
function send(cmd) {
  if (!handlers) return { ok: 0, err: 'not-init' };
  switch (cmd.t) {
    case 'led':
      if (!(cmd.room in state.led)) return { ok: 0, err: 'bad-room' };
      state.led[cmd.room] = cmd.v ? 1 : 0;
      break;
    case 'window':
      if (cmd.v === 'open' || cmd.v === 'close') {
        state.window.target = cmd.v === 'open' ? 100 : 0;
        // 已在目标位则不动,直接置终态(避免 0 位移却报 moving)
        state.window.state = state.window.pos === state.window.target
          ? (state.window.pos >= 100 ? 'open' : 'closed')
          : 'moving';
      }
      break;
    case 'curtain':
      if (cmd.v === 'stop') {
        if (state.curtain.state === 'moving') state.curtain.state = 'stopped';
      } else if (cmd.v === 'open' || cmd.v === 'close') {
        state.curtain.target = cmd.v === 'open' ? 100 : 0;
        // 已在目标位则直接置态,否则动画
        if (state.curtain.pos === state.curtain.target) {
          state.curtain.state = cmd.v === 'open' ? 'open' : 'closed';
        } else {
          state.curtain.state = 'moving';
        }
      }
      break;
    case 'fan':
      state.fan.on = cmd.v ? 1 : 0;
      // 开关打开而转速为 0 时自动给默认转速,避免"运行中 0%"的假运行
      if (cmd.v && !state.fan.speed) state.fan.speed = 60;
      break;
    case 'fan_dir':
      state.fan.dir = cmd.v ? 1 : 0;
      break;
    case 'fan_speed':
      // 0~100 PWM 占空比;拖到 0 即关闭(与固件 0% 停转一致),拖动即开机
      state.fan.speed = Math.min(100, Math.max(0, cmd.v | 0));
      state.fan.on = state.fan.speed > 0 ? 1 : 0;
      break;
    case 'report':
      break; // 请求上报:mock 直接回 state
    default:
      return { ok: 0, err: 'unknown-cmd' };
  }
  handlers.emit('state', snapshot());
  return { ok: 1, echo: cmd };
}

function getMode() { return mode; }

module.exports = { init, send, getMode, destroy };
