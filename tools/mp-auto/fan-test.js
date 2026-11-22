// 风扇转速验证:滑条 change 事件 → 状态回传 → 截图
// 场景:1) 初始态 2) 调速 35(应自动开机)3) 调速 0(应关闭)4) 开关打开(speed=0 应自动回 60)
const automator = require('miniprogram-automator');
const sleep = ms => new Promise(r => setTimeout(r, ms));

(async () => {
  let mp;
  for (let i = 0; i < 3 && !mp; i++) {
    try { mp = await automator.connect({ wsEndpoint: 'ws://localhost:9420' }); }
    catch (e) { console.log(`[retry ${i + 1}] ${e.message}`); await sleep(1500); }
  }
  if (!mp) throw new Error('connect failed');
  const page = await mp.currentPage();
  console.log('[page]', page.path);

  const fan = async () => (await page.data()).fan;

  console.log('[initial]', JSON.stringify(await fan()));

  const slider = await page.$('.fan-slider');
  if (!slider) throw new Error('no .fan-slider');

  await slider.trigger('change', { value: 35 });
  await sleep(400);
  console.log('[speed→35]', JSON.stringify(await fan()));

  await slider.trigger('change', { value: 0 });
  await sleep(400);
  console.log('[speed→0]', JSON.stringify(await fan()));

  const sw = await page.$('switch');
  await sw.trigger('change', { value: true });
  await sleep(400);
  console.log('[switch on]', JSON.stringify(await fan()));

  await mp.screenshot({ path: 'D:/ai-home/tools/mp-auto/shots/fan-speed-final.png' });
  console.log('[shot] fan-speed-final.png');
  await mp.disconnect();
})().catch(e => { console.error('[fail]', e.message); process.exit(1); });
