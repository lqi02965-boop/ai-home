// 终态展示 v2:数据驱动、幂等 —— 读 page.data() 判断当前态,只做必要的点击
// 目标终态:四灯全开 + 窗已开 + 帘 100% + 风扇开·反转
const automator = require('miniprogram-automator');
const OUT = 'D:/ai-home/tools/mp-auto/shots';
const sleep = ms => new Promise(r => setTimeout(r, ms));

async function tap(mp, sel, idx) {
  const page = await mp.currentPage();
  const els = await page.$$(sel);
  if (!els[idx]) throw new Error(`no ${sel}[${idx}]`);
  await els[idx].tap();
}
async function data(mp) {
  const page = await mp.currentPage();
  return page.data();
}
async function setLed(mp, idx, want) {
  for (let i = 0; i < 3; i++) {
    const d = await data(mp);
    if (!!d.leds[idx].on === want) return console.log(`[led${idx}] 已=${want}`);
    await tap(mp, '.led-card', idx);
    await sleep(500);
  }
  throw new Error(`led${idx} 未能置为 ${want}`);
}
async function waitCurtain(mp, target, timeoutMs) {
  const t0 = Date.now();
  while (Date.now() - t0 < timeoutMs) {
    const d = await data(mp);
    if (d.curtain.pos === target) return d;
    await sleep(400);
  }
  throw new Error(`curtain 未到 ${target}`);
}

(async () => {
  const mp = await automator.connect({ wsEndpoint: 'ws://localhost:9420' });

  if ((await data(mp)).linkMode !== 'mock') {
    mp.disconnect();
    throw new Error('此脚本只允许 mock 模式，cloud 模式请用 cloud-check.js 只读验收');
  }

  // 1) 四灯全开(幂等)
  await setLed(mp, 0, true);
  await setLed(mp, 1, true);
  await setLed(mp, 2, true);
  await setLed(mp, 3, true);

  // 2) 开窗(若未开)
  let d = await data(mp);
  if (d.window.state !== 'open') {
    await tap(mp, '.btn', 0);
    const t0 = Date.now();
    while (Date.now() - t0 < 4000) {
      d = await data(mp);
      if (d.window.state === 'open') break;
      await sleep(300);
    }
  }
  console.log('[window]', d.window.state);

  // 3) 开帘:从 0 走,~33% 时截"动作中",走到 100% 截终态
  d = await data(mp);
  if (d.curtain.pos !== 100) await tap(mp, '.btn', 2);
  const t0 = Date.now();
  while (Date.now() - t0 < 9000) {
    d = await data(mp);
    if (d.curtain.pos >= 33 && d.curtain.pos <= 45) {
      await mp.screenshot({ path: `${OUT}/02-curtain-moving.png` });
      console.log('[shot] 02 @', d.curtain.pos + '%');
      break;
    }
    await sleep(250);
  }
  d = await waitCurtain(mp, 100, 9000);
  console.log('[curtain] 100%');

  // 4) 风扇:开 + 反转(幂等)
  d = await data(mp);
  if (!d.fan.on) { await tap(mp, 'switch', 0); await sleep(400); }
  d = await data(mp);
  if (d.fan.dir !== 0) { await tap(mp, '.btn', 5); await sleep(400); }

  await mp.screenshot({ path: `${OUT}/03-all-on.png` });
  console.log('[shot] 03 终态');
  await mp.disconnect();
  console.log('[done]');
})().catch(e => { console.error('[fail]', e.message); process.exit(1); });
