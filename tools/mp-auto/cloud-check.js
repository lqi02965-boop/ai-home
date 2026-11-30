// Read-only cloud integration check: never actuates lamps or motors.
const assert = require('node:assert/strict');
const automator = require('miniprogram-automator');
(async () => {
  const mp = await automator.connect({ wsEndpoint: 'ws://localhost:9420' });
  try {
    await mp.reLaunch('/pages/index/index');
    let data;
    const deadline = Date.now() + 30000;
    do {
      await new Promise(r => setTimeout(r, 1000));
      const page = await mp.currentPage();
      data = await page.data();
      if (data.connection && (data.connection.connected || data.connection.error)) break;
    } while (Date.now() < deadline);
    assert.equal(data.linkMode, 'cloud');
    assert.equal(data.connection.connected, true, JSON.stringify(data.connection));
    console.log(JSON.stringify({ mode: data.linkMode, connection: data.connection, temp: data.temp, humi: data.humi }));
  } finally { mp.disconnect(); }
})().catch(err => { console.error(err.message); process.exitCode = 1; });
