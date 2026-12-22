// Plays build/web in headless Chrome with real mouse, key, touch and gamepad events: the stage intro, how it is skipped, retry, and which
// device the title explains.  node platform/test/intro.mjs [DIR for screenshots]
import { spawn } from 'node:child_process'; import { createServer } from 'node:http'; import { readFileSync, writeFileSync, mkdtempSync, rmSync, existsSync } from 'node:fs'; import path from 'node:path';
const root = path.resolve(import.meta.dirname, '../../build/web'), shots = process.argv[2], wait = ms => new Promise(r => setTimeout(r, ms));
const type = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm' };
const server = createServer((q, r) => { const f = path.join(root, q.url.split('?')[0] === '/' ? 'index.html' : q.url.split('?')[0]); if (!existsSync(f)) { r.writeHead(404); return r.end(); } r.writeHead(200, { 'content-type': type[path.extname(f)] || 'application/octet-stream' }); r.end(readFileSync(f)); }).listen(0);
const dir = mkdtempSync('/var/tmp/swarm-chrome.');
const chrome = spawn('google-chrome', ['--headless=new', `--user-data-dir=${dir}`, '--remote-debugging-port=0', '--no-first-run', '--mute-audio', '--window-size=1280,720', '--use-angle=gl-egl', '--ignore-gpu-blocklist', '--enable-gpu', 'about:blank'], { stdio: ['ignore', 'ignore', 'pipe'] });
let failed = 0; const check = (name, ok, seen) => { if (!ok) failed++; console.log(ok ? 'ok  ' : 'FAIL', name, seen === undefined ? '' : JSON.stringify(seen)); };
try {
  const ws = await new Promise((ok, no) => { let s = ''; chrome.stderr.on('data', d => { s += d; const m = /ws:\/\/\S+/.exec(s); if (m) ok(m[0]); }); setTimeout(() => no(new Error('chrome did not start: ' + s)), 15000); });
  const page = (await (await fetch('http://' + new URL(ws).host + '/json')).json()).find(p => p.type === 'page'), sock = new WebSocket(page.webSocketDebuggerUrl); await new Promise(r => sock.onopen = r);
  let id = 0; const pend = new Map(), send = (method, params = {}) => new Promise(r => { pend.set(++id, r); sock.send(JSON.stringify({ id, method, params })); });
  sock.onmessage = e => { const m = JSON.parse(e.data); if (m.id) { pend.get(m.id)?.(m.result ?? m.error); pend.delete(m.id); } else if (m.method === 'Runtime.exceptionThrown') check('no exceptions', false, m.params.exceptionDetails.exception?.description); };
  const js = async e => (await send('Runtime.evaluate', { expression: e, returnByValue: true })).result?.value, st = () => js('window.swarmStats');
  const until = async (f, ms = 15000) => { let s; for (const end = Date.now() + ms; Date.now() < end; await wait(15)) { s = await st(); if (s && f(s)) return s; } return s; };
  const snap = async n => { if (shots) writeFileSync(path.join(shots, n + '.png'), Buffer.from((await send('Page.captureScreenshot', { format: 'png' })).data, 'base64')); };
  const KEY = { Space: [' ', 32], KeyD: ['d', 68], KeyW: ['w', 87], ShiftLeft: ['Shift', 16] };
  const key = (code, down) => send('Input.dispatchKeyEvent', { type: down ? 'rawKeyDown' : 'keyUp', code, key: KEY[code][0], windowsVirtualKeyCode: KEY[code][1] });
  const mouse = (type, x, y, button = 'none') => send('Input.dispatchMouseEvent', { type: 'mouse' + type, x, y, button, buttons: type === 'Pressed' ? (button === 'right' ? 2 : 1) : 0, clickCount: button === 'none' ? 0 : 1 });
  const touch = (type, ...p) => send('Input.dispatchTouchEvent', { type: 'touch' + type, touchPoints: p.map(([id, x, y]) => ({ id, x, y })) });
  const load = async (query, W = 1280, H = 720, phone = false) => {
    await send('Page.navigate', { url: 'about:blank' }); await send('Emulation.setDeviceMetricsOverride', { width: W, height: H, deviceScaleFactor: phone ? 2 : 1, mobile: phone });
    await send('Emulation.setTouchEmulationEnabled', { enabled: phone, maxTouchPoints: 5 });
    await send('Emulation.setEmulatedMedia', { features: phone ? [{ name: 'pointer', value: 'coarse' }, { name: 'hover', value: 'none' }] : [] });
    await send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/?${query}` }); return until(s => s.time > .3);
  };
  await send('Runtime.enable'); await send('Page.enable');

  let s = await load('seed=1'); check('computer title', s.device === 'computer' && s.phase === 0, s.device); await wait(1500); await snap('title-computer');
  await mouse('Moved', 700, 300); await mouse('Pressed', 700, 300, 'left'); await wait(60); await mouse('Released', 700, 300, 'left');
  s = await until(s => s.intro > 0); check('a click on the title opens the intro', s.intro > 0 && s.stage === 1, s.intro); const full = s.timeLeft; await wait(1100); await snap('intro-computer');
  s = await st(); check('stage time stands still in the intro', s.intro > 0 && s.timeLeft === full, s.timeLeft);
  await key('KeyW', 1); s = await until(s => s.intro === 0); await wait(300); s = await st(); check('a key skips; held steering counts at once', s.ship[1] > 1, s.ship); await key('KeyW', 0);

  s = await load('seed=1&stage=1'); check('a stage opened by its link has taken its first step, or its enemies have no size', s.intro > 0 && s.timeLeft < 30, s.timeLeft); s = await until(s => s.intro === 0); check('left alone it ends by itself with the stage time full', s.timeLeft > 29.7 && s.phase === 1, s.timeLeft);

  const skips = {
    'left click': [() => mouse('Pressed', 900, 300, 'left'), () => mouse('Released', 900, 300, 'left')], 'right click': [() => mouse('Pressed', 900, 300, 'right'), () => mouse('Released', 900, 300, 'right')],
    'space': [() => key('Space', 1), () => key('Space', 0)], 'shift': [() => key('ShiftLeft', 1), () => key('ShiftLeft', 0)],
  };
  for (const [name, [down, up]] of Object.entries(skips)) {
    await load('seed=1&stage=2'); s = await st(); check(name + ': pressed in the intro', s.intro > .5, s.intro); await down(); s = await until(s => s.intro === 0, 1000); check(name + ' skips', s.intro === 0 && s.timeLeft > 34.7, s.timeLeft);
    await wait(500); s = await st(); const c = s.charge, d = s.dash; await up(); await wait(400); s = await st(); check(name + ' neither charges, spends nor dashes', c === 0 && d === 1 && s.phase === 1 && s.charge === 0 && s.dash === 1, { c, d, phase: s.phase });
    await down(); await wait(250); s = await st(); check(name + ' works on the next press', name === 'right click' || name === 'shift' ? s.dash < 1 : s.charge > 0, { charge: s.charge, dash: s.dash }); await up();
  }

  await load('seed=1&stage=2&no-intro'); await key('Space', 1); await wait(500); await key('Space', 0); s = await until(s => s.phase === 2, 30000); check('a poor blast fails', s.phase === 2, s.percent); await wait(900); await snap('result-computer');
  await key('Space', 1); s = await until(s => s.phase === 1, 2000); check('retry is instant, without intro', s.phase === 1 && s.intro === 0, s.timeLeft); await wait(250); await snap('retry'); let t = (await st()).timeLeft; check('and time runs', t < s.timeLeft, t); check('the held key does not charge', (await st()).charge === 0); await key('Space', 0);

  for (const [n, W, H] of [['portrait', 390, 844], ['landscape', 844, 390]]) {
    s = await load('seed=1', W, H, true); check(n + ' phone: its title before any touch', s.device === 'touch' && s.phase === 0, s.device); await wait(1500); await snap('title-' + n);
    await touch('Start', [1, W*.7, H*.5]); await wait(60); await touch('End'); s = await until(s => s.intro > 0); await wait(1200); await snap('intro-' + n);
    await touch('Start', [1, W*.7, H*.5]); s = await until(s => s.intro === 0, 1000); await wait(400); let c = (await st()).charge; await touch('End'); await wait(300); s = await st(); check(n + ': a tap skips and does not charge', c === 0 && s.phase === 1 && s.charge === 0, c); await snap('play-' + n);
    await touch('Start', [2, W*.2, H*.7]); await touch('Move', [2, W*.2 + 45, H*.7]); await wait(150); const a = (await st()).ship[0]; await wait(500); const b = (await st()).ship[0]; check(n + ': the thumb steers', b - a > 4, b - a); await touch('End');
  }

  await load('seed=1'); await js(`{ const pad = { id: 'test', index: 0, connected: true, mapping: 'standard', timestamp: 1, axes: [0,0,0,0], buttons: Array.from({length: 17}, () => ({ pressed: false, touched: false, value: 0 })) }; window.testPad = pad; navigator.getGamepads = () => [pad, null, null, null]; const e = new Event('gamepadconnected'); e.gamepad = pad; window.dispatchEvent(e); }`);
  await wait(300); check('a connected pad that is not used changes nothing', (await st()).device === 'computer'); await js('testPad.axes = [.9,0,0,0], testPad.timestamp++'); await wait(300); s = await st(); check('its stick brings the pad title', s.device === 'gamepad', s.device); await js('testPad.axes = [0,0,0,0], testPad.timestamp++'); await snap('title-gamepad');
  await mouse('Moved', 300, 300); await wait(50); await mouse('Moved', 400, 320); await wait(200); check('the mouse takes it back', (await st()).device === 'computer');
  sock.close();
} catch (e) { console.log(String(e.stack)); failed++; } finally { chrome.kill(); await new Promise(r => { chrome.on('exit', r); setTimeout(r, 4000); }); server.close(); await wait(300); rmSync(dir, { recursive: true, force: true, maxRetries: 5 }); }
console.log(failed ? failed + ' failed' : 'all passed'); process.exit(failed ? 1 : 0);
