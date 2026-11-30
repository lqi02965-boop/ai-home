const http = require('node:http');
const crypto = require('node:crypto');
const { createClient } = require('./iotda');

function createServer(cfg, cloud = createClient(cfg)) {
  return http.createServer(async (req, res) => {
    res.setHeader('Content-Type', 'application/json; charset=utf-8');
    res.setHeader('Cache-Control', 'no-store');
    const reply = (status, body) => { res.writeHead(status); res.end(JSON.stringify(body)); };
    const provided = Buffer.from(req.headers.authorization || '');
    const expected = Buffer.from('Bearer ' + cfg.gatewayToken);
    if (!cfg.gatewayToken || provided.length !== expected.length || !crypto.timingSafeEqual(provided, expected)) {
      return reply(401, { error: 'UNAUTHORIZED' });
    }
    try {
      if (req.method === 'GET' && req.url === '/api/state') return reply(200, await cloud.state());
      if (req.method === 'POST' && req.url === '/api/commands') {
        let body = '';
        for await (const chunk of req) {
          body += chunk;
          if (Buffer.byteLength(body) > 2048) return reply(413, { error: 'BODY_TOO_LARGE' });
        }
        let cmd;
        try { cmd = JSON.parse(body); } catch { return reply(400, { error: 'BAD_JSON' }); }
        return reply(200, { ok: true, result: await cloud.send(cmd) });
      }
      reply(404, { error: 'NOT_FOUND' });
    } catch (err) {
      const code = err.message || 'CLOUD_ERROR';
      const status = code.startsWith('BAD_') ? 400 : code === 'DEVICE_OFFLINE' ? 409 : 502;
      // Never return provider bodies, authentication payloads or passwords to the client.
      reply(status, { error: /^[A-Z0-9_.-]+$/.test(code) ? code : 'CLOUD_ERROR' });
    }
  });
}
if (require.main === module) {
  const cfg = require('./config.local.json');
  for (const key of ['domainName', 'iamUser', 'iamPass', 'projectId', 'appEndpoint', 'deviceId', 'gatewayToken']) {
    if (!cfg[key]) throw new Error('Missing config: ' + key);
  }
  createServer(cfg).listen(cfg.port || 8787, cfg.host || '127.0.0.1', () => {
    console.log('AIHome IoTDA gateway listening on port ' + (cfg.port || 8787));
  });
}
module.exports = { createServer };
