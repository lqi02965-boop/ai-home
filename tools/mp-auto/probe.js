const automator = require('miniprogram-automator');
(async () => {
  const mp = await automator.connect({ wsEndpoint: 'ws://localhost:9420' });
  const page = await mp.currentPage();
  const d = await page.data();
  console.log(JSON.stringify({ window: d.window, curtain: d.curtain, fan: d.fan, leds: d.leds }));
  await mp.disconnect();
})().catch(e => { console.error('[fail]', e.message); process.exit(1); });
