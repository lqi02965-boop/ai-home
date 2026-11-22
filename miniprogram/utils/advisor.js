// ============================================================
// 通风建议器(F8 场景联动首片):温湿度 → 是否开窗通风 + 风扇转速
// 纯函数、无副作用;建议在小程序端计算 —— state 帧已含 temp/humi,
// 执行用的 window/fan_speed 指令协议现成,固件与协议零改动
//
// 阈值依据通用室内舒适区间(约 18~26℃ / 40~70%RH)分五档:
//   高温 ≥28℃ 或 高湿 ≥80%  → 强通风:开窗 + 风扇 100%
//   偏热 ≥26℃ 或 偏湿 ≥70%  → 建议通风:开窗 + 风扇 60%
//   低温 <15℃                → 关窗保温,不建议通风(无动作)
//   舒适 18~26℃ 且湿度 ≤70% → 无需通风(无动作)
//   其余(15~18℃ 过渡带)     → 可短时换气:开窗 + 风扇 30%
// DHT11 读不到(temp=humi=0)时不产生建议,只提示等采样
// ============================================================

const FAN_STRONG = 100;   // 强通风档
const FAN_MID    = 60;    // 常规通风档
const FAN_SOFT   = 30;    // 短时换气档

// 有动作的建议(开窗与否看当前窗态:已开就只推风扇,免重复指令)
function openAdvice(detail, winState, fanSpeed) {
  return {
    level: 'open',
    icon: '🌀',
    title: '建议开窗通风',
    detail,
    action: {
      fanSpeed,
      openWindow: winState !== 'open'
    }
  };
}

function advise(temp, humi, winState) {
  const t = Number(temp);
  const h = Number(humi);

  // 数据无效(DHT11 未读到时固件上报全 0):不产生建议
  if (!isFinite(t) || !isFinite(h) || (t === 0 && h === 0)) {
    return { level: 'none', icon: '🛰', title: '暂无环境数据', detail: '等待温湿度采样…', action: null };
  }
  if (t >= 28 || h >= 80) {
    return openAdvice(`当前 ${t}°C / ${h}%RH,闷热潮湿,建议强通风`, winState, FAN_STRONG);
  }
  if (t >= 26 || h >= 70) {
    return openAdvice(`当前 ${t}°C / ${h}%RH,偏热或偏湿,建议换气`, winState, FAN_MID);
  }
  if (t < 15) {
    return { level: 'info', icon: '❄', title: '低温时段 · 建议关窗保温', detail: `当前 ${t}°C,开窗散热得不偿失`, action: null };
  }
  if (t >= 18) {
    return { level: 'info', icon: '🍃', title: '环境舒适 · 暂无需通风', detail: `当前 ${t}°C / ${h}%RH,保持即可`, action: null };
  }
  return openAdvice(`当前 ${t}°C,略凉,可短时换气`, winState, FAN_SOFT);
}

module.exports = { advise };
