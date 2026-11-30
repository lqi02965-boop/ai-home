function createCloud(config, onState, onStatus) {
  let stopped = false, timer = null, busy = false, queued = Promise.resolve();
  let lastOnline = false;
  const tasks = new Set();
  const notify = value => { if (!stopped && onStatus) onStatus(value); };
  function request(path, method, data) {
    return new Promise((resolve, reject) => {
      if (stopped) return reject(new Error('STOPPED'));
      let task;
      task = wx.request({
        url: config.baseUrl.replace(/\/$/, '') + path, method, data, timeout: 40000,
        header: { Authorization: 'Bearer ' + config.token, 'Content-Type': 'application/json' },
        success(res) {
          if (res.statusCode >= 200 && res.statusCode < 300) resolve(res.data);
          else reject(new Error((res.data && res.data.error) || 'HTTP_' + res.statusCode));
        }, fail: () => reject(new Error('NETWORK_ERROR')),
        complete: () => tasks.delete(task)
      });
      tasks.add(task);
    });
  }
  async function poll() {
    if (stopped || busy) return;
    busy = true;
    try {
      const result = await request('/api/state', 'GET');
      if (stopped) return;
      lastOnline = !!result.online;
      if (result.state) onState(result.state);
      notify({ connected: true, online: lastOnline, hasReport: !!result.state,
        reportedAt: result.reportedAt, error: '',
        text: lastOnline ? (result.state ? '设备在线' : '在线 · 等待上报') :
          (result.state ? '设备离线 · 最近上报' : '设备离线 · 等待首次上报') });
    } catch (err) {
      lastOnline = false;
      notify({ connected: false, online: false, error: err.message, text: '云端未连接' });
    } finally { busy = false; }
  }
  notify({ connected: false, online: false, text: '连接华为云中…', error: '' });
  poll();
  timer = setInterval(poll, config.pollMs || 5000);
  return {
    send(cmd) {
      const run = async () => {
        if (stopped) return { ok: 0, err: 'STOPPED' };
        if (!lastOnline) return { ok: 0, err: 'DEVICE_OFFLINE' };
        try {
          await request('/api/commands', 'POST', cmd);
          if (stopped) return { ok: 0, err: 'STOPPED' };
          await poll();
          return { ok: 1 };
        } catch (err) { return { ok: 0, err: err.message }; }
      };
      queued = queued.then(run, run);
      return queued;
    },
    destroy() { stopped = true; clearInterval(timer); tasks.forEach(t => { if (t.abort) t.abort(); }); tasks.clear(); }
  };
}
module.exports = { createCloud };
