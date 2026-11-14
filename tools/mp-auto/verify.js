// 自动化验收 v3:每次点击都重新 currentPage() + 重新查询元素
const automator = require('miniprogram-automator');

const OUT = 'D:/ai-home/tools/mp-auto/shots';
const sleep = ms => new Promise(r => setTimeout(r, ms));

// .btn 序号(wxml 固定顺序):0 开窗 / 1 关窗 / 2 开帘 / 3 暂停 / 4 关帘 / 5 换向
async function tapWithRetry(mp, selector, idx) {
  for (let i = 0; i < 4; i++) {
    try {
      const page = await mp.currentPage();
      const els = await page.$$(selector);
      if (!els[idx]) throw new Error(`no ${selector}[${idx}](共 ${els.length})`);
      await els[idx].tap();
      return;
    } catch (e) {
      console.log(`[retry ${i + 1}] ${e.message}`);
      await sleep(900);
    }
  }
  throw new Error(`tap failed: ${selector}[${idx}]`);
}

(async () => {
  const miniProgram = await automator.connect({ wsEndpoint: 'ws://localhost:9420' });
  console.log('[ok] connected');
  const page = await miniProgram.currentPage();
  console.log('[page]', page.path);

  await sleep(800);
  await tapWithRetry(miniProgram, '.led-card', 0);   // 客厅 → 关
  await sleep(500);
  await tapWithRetry(miniProgram, '.btn', 0);        // 开窗
  await sleep(2600);
  await tapWithRetry(miniProgram, '.btn', 2);        // 开帘
  await sleep(1000);
  await miniProgram.screenshot({ path: `${OUT}/auto-02-interacted.png` });
  console.log('[shot] 02 窗已开/帘动作中');

  await sleep(6500);                                 // 帘走完
  await tapWithRetry(miniProgram, '.led-card', 0);   // 客厅 → 开(前次已点成关,点回)
  await sleep(300);
  // 风扇:switch 是原生组件,按标签名选;先开再换向
  await tapWithRetry(miniProgram, 'switch', 0);
  await sleep(300);
  await tapWithRetry(miniProgram, '.btn', 5);        // 换向
  await sleep(500);
  await miniProgram.screenshot({ path: `${OUT}/auto-03-final.png` });
  console.log('[shot] 03 终态');

  await miniProgram.disconnect();
  console.log('[done]');
})().catch(e => { console.error('[fail]', e.message); process.exit(1); });
