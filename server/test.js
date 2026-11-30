const test = require('node:test');
const assert = require('node:assert/strict');
const { command, fromShadow, createClient } = require('./iotda');
const { createServer } = require('./index');

test('all seven commands map to IoTDA and reject malformed values', () => {
  for (const cmd of [{ t: 'led', room: 'living', v: 1 }, { t: 'fan', v: 0 },
    { t: 'fan_dir', v: 1 }, { t: 'fan_speed', v: 70 }, { t: 'window', v: 'open' },
    { t: 'curtain', v: 'stop' }, { t: 'report' }]) {
    const mapped = command(cmd);
    assert.equal(mapped.service_id, 'AIHome');
    assert.equal(mapped.command_name, cmd.t);
    assert.equal(mapped.paras.t, undefined);
  }
  for (const cmd of [{ t: 'fan_speed', v: 101 }, { t: 'fan', v: '1' },
    { t: 'window', v: 'stop' }, { t: 'led', room: 'unknown', v: 1 }, { t: 'arbitrary' }]) {
    assert.throws(() => command(cmd));
  }
});
test('shadow uses only AIHome reported data, never desired or another service', () => {
  assert.equal(fromShadow({ shadow: [{ service_id: 'AIHome', desired: { properties: { temp: 30 } } }] }).state, null);
  const r = fromShadow({ shadow: [{ service_id: 'other', reported: { properties: { temp: 99 } } },
    { service_id: 'AIHome', reported: { event_time: 'now', properties: { temp: 25, humi: 50,
      led_living: 1, fan_speed: 70, fan_on: 1, fan_dir: 0, curtain_pos: 35 } } }] });
  assert.equal(r.state.temp, 25);
  assert.equal(r.state.led.living, 1);
  assert.equal(r.state.fan.speed, 70);
  assert.equal(r.state.curtain.pos, 35);
});
test('IAM login is shared and offline commands never POST to physical device', async () => {
  let authCount = 0, writes = 0;
  const transport = async (url, method) => {
    if (url.includes('/auth/tokens')) {
      authCount++;
      await new Promise(r => setTimeout(r, 5));
      return { headers: { 'x-subject-token': 'test' }, data: { token: { expires_at: new Date(Date.now() + 3600000).toISOString() } } };
    }
    if (method === 'POST') writes++;
    return { data: url.endsWith('/shadow') ? { shadow: [] } : { status: 'INACTIVE' } };
  };
  const c = createClient({ appEndpoint: 'example.com', projectId: 'p', deviceId: 'd', serviceId: 'AIHome' }, transport);
  assert.equal((await c.state()).online, false);
  assert.equal(authCount, 1);
  await assert.rejects(c.send({ t: 'report' }), /DEVICE_OFFLINE/);
  assert.equal(writes, 0);
});
test('HTTP gateway authenticates, rejects malformed JSON and returns cloud status', async () => {
  const server = createServer({ gatewayToken: 'test' }, { state: async () => ({ online: false, state: null }), send: async cmd => command(cmd) });
  await new Promise(r => server.listen(0, '127.0.0.1', r));
  const base = 'http://127.0.0.1:' + server.address().port;
  try {
    assert.equal((await fetch(base + '/api/state')).status, 401);
    const headers = { Authorization: 'Bearer test' };
    assert.equal((await (await fetch(base + '/api/state', { headers })).json()).online, false);
    assert.equal((await fetch(base + '/api/commands', { method: 'POST', headers, body: '{' })).status, 400);
    assert.equal((await fetch(base + '/api/commands', { method: 'POST', headers, body: JSON.stringify({ t: 'fan_speed', v: 500 }) })).status, 400);
  } finally { await new Promise(r => server.close(r)); }
});
test('online command is delivered once and device rejection is not success', async () => {
  let sent;
  let rejectDevice = false;
  const transport = async (url, method, headers, data) => {
    if (url.includes('/auth/tokens')) return { headers: { 'x-subject-token': 'test' },
      data: { token: { expires_at: new Date(Date.now() + 3600000).toISOString() } } };
    if (method === 'POST') {
      sent = data;
      return { data: { command_id: 'test', response: { result_code: rejectDevice ? 1 : 0 } } };
    }
    return { data: { status: 'ONLINE' } };
  };
  const c = createClient({ appEndpoint: 'example.com', deviceId: 'd', projectId: 'p', serviceId: 'AIHome' }, transport);
  assert.equal((await c.send({ t: 'led', room: 'bath', v: 1 })).command_id, 'test');
  assert.deepEqual(sent, { service_id: 'AIHome', command_name: 'led', paras: { room: 'bath', v: 1 } });
  rejectDevice = true;
  await assert.rejects(c.send({ t: 'report' }), /DEVICE_REJECTED/);
});
test('mini-program cloud has no mock state, reports offline and cleans polling', async () => {
  const { createCloud } = require('../miniprogram/utils/cloud');
  const statuses = [], states = [];
  global.wx = { request(options) {
    setImmediate(() => { options.success({ statusCode: 200, data: { online: false, state: null } }); options.complete(); });
    return { abort() {} };
  } };
  const cloud = createCloud({ baseUrl: 'http://test', token: 'test' }, s => states.push(s), s => statuses.push(s));
  await new Promise(r => setTimeout(r, 10));
  assert.equal(statuses.at(-1).connected, true);
  assert.equal(statuses.at(-1).online, false);
  assert.equal(states.length, 0);
  assert.deepEqual(await cloud.send({ t: 'report' }), { ok: 0, err: 'DEVICE_OFFLINE' });
  cloud.destroy();
  delete global.wx;
});
