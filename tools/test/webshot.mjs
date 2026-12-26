// Opens build/browser/game in headless Chrome and checks it.  node tools/test/webshot.mjs "query" out.png [--gpu] [--wait MS] [--keys "Space:1000,KeyD:3000"] [--size WxH]
import { spawn } from 'node:child_process'; import { createServer } from 'node:http'; import { readFileSync, writeFileSync, mkdtempSync, rmSync, existsSync } from 'node:fs'; import path from 'node:path'; import { tmpdir } from 'node:os';
const [query, out, ...rest] = process.argv.slice(2), opt = n => { const i = rest.indexOf('--' + n); return i < 0 ? null : rest[i + 1] ?? true; };
const root = path.resolve(import.meta.dirname, '../../build/browser/game'), [W, H] = (opt('size') || '1280x720').split('x').map(Number);
const type = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm' };
const server = createServer((q, r) => { const f = path.join(root, q.url.split('?')[0] === '/' ? 'index.html' : q.url.split('?')[0]); if (!existsSync(f)) { r.writeHead(404); return r.end(); } r.writeHead(200, { 'content-type': type[path.extname(f)] || 'application/octet-stream' }); r.end(readFileSync(f)); }).listen(0);
const dir = mkdtempSync(path.join(tmpdir(), 'swarm-chrome.'));
const gpu = rest.includes('--gpu') ? ['--use-angle=gl-egl', '--ignore-gpu-blocklist', '--enable-gpu'] : ['--use-angle=swiftshader', '--enable-unsafe-swiftshader'];
const chrome = spawn('google-chrome', ['--headless=new', `--user-data-dir=${dir}`, '--remote-debugging-port=0', '--password-store=basic', '--no-first-run', '--mute-audio', `--window-size=${W},${H}`, ...gpu, 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
const wait = ms => new Promise(r => setTimeout(r, ms)); let code = 0;
try {
  const ws = await new Promise((ok, no) => { let s = ''; chrome.stderr.on('data', d => { s += d; const m = /ws:\/\/\S+/.exec(s); if (m) ok(m[0]); }); setTimeout(() => no(new Error('chrome did not start: ' + s)), 15000); });
  const base = 'http://' + new URL(ws).host, page = (await (await fetch(base + '/json')).json()).find(p => p.type === 'page'), sock = new WebSocket(page.webSocketDebuggerUrl); await new Promise(r => sock.onopen = r);
  let id = 0; const pend = new Map(), send = (method, params = {}) => new Promise(r => { pend.set(++id, r); sock.send(JSON.stringify({ id, method, params })); });
  sock.onmessage = e => { const m = JSON.parse(e.data); if (m.id) { pend.get(m.id)?.(m.result ?? m.error); pend.delete(m.id); } else if (m.method === 'Runtime.consoleAPICalled') console.log('console:', ...m.params.args.map(a => a.value ?? a.description)); else if (m.method === 'Runtime.exceptionThrown') { console.log('exception:', m.params.exceptionDetails.exception?.description); code = 1; } };
  const js = async e => (await send('Runtime.evaluate', { expression: e, returnByValue: true })).result?.value;
  await send('Runtime.enable'); await send('Page.enable'); await send('Emulation.setDeviceMetricsOverride', { width: W, height: H, deviceScaleFactor: 1, mobile: false });
  await send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/?${query}` });
  const snap = async f => writeFileSync(f, Buffer.from((await send('Page.captureScreenshot', { format: 'png' })).data, 'base64'));
  if (/(^|&)at=/.test(query)) { for (let i = 0; i < 600 && !(await js('window.swarmStats?.ready')); i++) await wait(200); }
  else {
    for (let i = 0; i < 100 && !(await js('!!window.swarmStats')); i++) await wait(100);
    const vk = { Space: 32, KeyW: 87, KeyA: 65, KeyS: 83, KeyD: 68, KeyR: 82, Enter: 13 }; let n = 0;
    for (const k of (opt('keys') || '').split(',').filter(Boolean)) { const [c, ms] = k.split(':'), p = { code: c, key: c === 'Space' ? ' ' : c.replace('Key', '').toLowerCase(), windowsVirtualKeyCode: vk[c] }; if (vk[c]) await send('Input.dispatchKeyEvent', { type: 'keyDown', ...p }); await wait(+ms); if (vk[c]) await send('Input.dispatchKeyEvent', { type: 'keyUp', ...p }); await wait(60); console.log(k, JSON.stringify(await js('({p:swarmStats.phase,s:swarmStats.stage,pct:swarmStats.percent})'))); if (rest.includes('--each')) await snap(out.replace('.png', `-${++n}.png`)); }
    // --touch "id:x:y:down|move|up:ms,..." with x and y from 0 to 1
    const held = new Map(); for (const t of (opt('touch') || '').split(',').filter(Boolean)) { const [i, x, y, kind, ms] = t.split(':'); if (kind === 'up') held.delete(i); else held.set(i, { id: +i, x: x * W, y: y * H }); await send('Input.dispatchTouchEvent', { type: { down: 'touchStart', move: 'touchMove', up: 'touchEnd' }[kind], touchPoints: [...held.values()] }); await wait(+ms); console.log(t, JSON.stringify(await js('({p:swarmStats.phase,pct:swarmStats.percent})'))); }
    await wait(+(opt('wait') || 0)); if (opt('js')) { console.log('js:', JSON.stringify(await js(opt('js')))); await wait(400); }
  }
  await wait(300); console.log(JSON.stringify(await js('window.swarmStats'))); await snap(out); sock.close();
} catch (e) { console.log(String(e)); code = 1; } finally { chrome.kill(); await new Promise(r => { chrome.on('exit', r); setTimeout(r, 4000); }); server.close(); await wait(300); rmSync(dir, { recursive: true, force: true, maxRetries: 5 }); }
process.exit(code);
