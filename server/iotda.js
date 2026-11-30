const https = require('node:https');

function request(url, method, headers, data) {
  return new Promise((resolve, reject) => {
    const body = data === undefined ? undefined : JSON.stringify(data);
    const req = https.request(url, { method, headers: { 'Content-Type': 'application/json', ...headers } }, res => {
      let text = '';
      res.on('data', chunk => { text += chunk; });
      res.on('end', () => {
        try {
          const value = text ? JSON.parse(text) : {};
          if (res.statusCode < 200 || res.statusCode >= 300 || value.error_code) {
            const err = new Error(value.error_code || 'CLOUD_HTTP_' + res.statusCode);
            err.status = res.statusCode;
            return reject(err);
          }
          resolve({ data: value, headers: res.headers });
        } catch (err) { reject(err); }
      });
    });
    req.setTimeout(35000, () => req.destroy(new Error('CLOUD_TIMEOUT')));
    req.on('error', reject);
    if (body) req.write(body);
    req.end();
  });
}

function command(cmd, serviceId = 'AIHome') {
  if (!cmd || typeof cmd !== 'object') throw new Error('BAD_COMMAND');
  const paras = {};
  if (cmd.t === 'led') {
    if (!['living', 'kitchen', 'bath', 'bed'].includes(cmd.room)) throw new Error('BAD_ROOM');
    paras.room = cmd.room;
  }
  if (['led', 'fan', 'fan_dir'].includes(cmd.t)) {
    if (cmd.v !== 0 && cmd.v !== 1) throw new Error('BAD_VALUE');
    paras.v = cmd.v;
  } else if (cmd.t === 'fan_speed') {
    if (!Number.isInteger(cmd.v) || cmd.v < 0 || cmd.v > 100) throw new Error('BAD_SPEED');
    paras.v = cmd.v;
  } else if (cmd.t === 'window' || cmd.t === 'curtain') {
    const values = cmd.t === 'window' ? ['open', 'close'] : ['open', 'close', 'stop'];
    if (!values.includes(cmd.v)) throw new Error('BAD_VALUE');
    paras.v = cmd.v;
  } else if (cmd.t !== 'report') throw new Error('BAD_COMMAND');
  return { service_id: serviceId, command_name: cmd.t, paras };
}

function fromShadow(data, serviceId = 'AIHome') {
  const service = (data.shadow || []).find(s => s.service_id === serviceId);
  const reported = service && service.reported;
  const p = reported && reported.properties;
  if (!p || !Object.keys(p).length) return { state: null, reportedAt: null };
  return { reportedAt: reported.event_time || null, state: {
    temp: p.temp == null ? null : Number(p.temp), humi: p.humi == null ? null : Number(p.humi),
    led: { living: p.led_living, kitchen: p.led_kitchen, bath: p.led_bath, bed: p.led_bed },
    window: { state: p.window_state, pos: p.window_pos },
    curtain: { state: p.curtain_state, pos: p.curtain_pos },
    fan: { on: p.fan_on, dir: p.fan_dir, speed: p.fan_speed }
  } };
}

function createClient(cfg, transport = request) {
  let token = '', expires = 0, pending;
  async function auth() {
    if (token && Date.now() < expires) return token;
    if (!pending) pending = transport('https://iam.myhuaweicloud.com/v3/auth/tokens', 'POST', {}, {
      auth: { identity: { methods: ['password'], password: { user: {
        domain: { name: cfg.domainName }, name: cfg.iamUser, password: cfg.iamPass
      } } }, scope: { project: { id: cfg.projectId } } }
    }).then(r => {
      token = r.headers['x-subject-token'];
      if (!token) throw new Error('IAM_NO_TOKEN');
      expires = Math.min(Date.now() + 20 * 3600000, Date.parse(r.data.token.expires_at) - 60000);
      return token;
    }).finally(() => { pending = null; });
    return pending;
  }
  const base = 'https://' + cfg.appEndpoint + '/v5/iot/' + encodeURIComponent(cfg.projectId) +
    '/devices/' + encodeURIComponent(cfg.deviceId);
  async function call(method, path, data, retry = true) {
    try { return (await transport(base + path, method, { 'X-Auth-Token': await auth() }, data)).data; }
    catch (err) {
      if (err.status === 401 && retry) { token = ''; return call(method, path, data, false); }
      throw err;
    }
  }
  return {
    async state() {
      const [device, shadow] = await Promise.all([call('GET', ''), call('GET', '/shadow')]);
      return { ...fromShadow(shadow, cfg.serviceId), online: device.status === 'ONLINE',
        deviceStatus: device.status, deviceId: cfg.deviceId };
    },
    async send(cmd) {
      const payload = command(cmd, cfg.serviceId);
      const device = await call('GET', '');
      if (device.status !== 'ONLINE') throw new Error('DEVICE_OFFLINE');
      const result = await call('POST', '/commands', payload);
      const response = result.response;
      if (response && response.result_code != null && Number(response.result_code) !== 0) throw new Error('DEVICE_REJECTED');
      return result;
    }
  };
}
module.exports = { createClient, command, fromShadow };
