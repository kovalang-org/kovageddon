const $ = (id) => document.getElementById(id);
// Test hooks: every query parameter becomes the command-line flag of the same name (?seed=7&stage=2&auto&at=9).
const args = [];
new URLSearchParams(location.search).forEach(function (v, k) {
  if (['seed', 'stage', 'zen', 'at', 'size', 'quality', 'bench'].includes(k) && /^[\d.,x]+$/.test(v))
    args.push('--' + k, v);
  else if (['auto', 'title', 'touch', 'pad', 'no-intro', 'fps'].includes(k)) args.push('--' + k);
});
function fail(text) {
  $('load').classList.remove('done');
  $('bar').style.display = 'none';
  $('msg').textContent = text;
}
window.addEventListener('error', () => fail('Kovageddon stopped working. Reload the page to try again.'));
window.addEventListener('unhandledrejection', () =>
  fail('Kovageddon stopped working. Reload the page to try again.'),
);

/** @returns {string[]} */
export function options() {
  return args;
}

/** @returns {boolean} */
export function reduced() {
  return matchMedia('(prefers-reduced-motion: reduce)').matches;
}

const scores = ['best', 'average', 'zen', 'zenbest', 'off'];
/** @returns {number[] | null} */
export function load() {
  try {
    return scores.map((key) => parseFloat(localStorage.getItem('swarm.' + key)) || 0);
  } catch {
    return null;
  }
}

/** @param {Float64Array} values @returns {boolean} */
export function store(values) {
  try {
    scores.forEach((key, i) => {
      if (values[i] > 0) localStorage.setItem('swarm.' + key, String(values[i]));
    });
    return true;
  } catch {
    return false;
  }
}

/** @param {boolean} hand */
export function cursor(hand) {
  $('canvas').style.cursor = hand ? 'pointer' : 'crosshair';
}

/** @param {boolean} on */
export function paused(on) {
  isPaused = on;
  badge();
}

/** @param {Uint8Array} pixels @param {number} w @param {number} h */
export function picture(pixels, w, h) {
  window.swarmPicture(pixels, w, h);
}

/** @param {number} n @returns {Uint8Array} */
export function readPixels(n) {
  const gl = $('canvas').getContext('webgl2');
  const pixels = new Uint8Array(n);
  gl.getBufferSubData(gl.PIXEL_PACK_BUFFER, 0, pixels);
  return pixels;
}

/** @param {Float64Array} values */
export function phase(values) {
  const [phase, stage, percent, zen, average, total, best] = values;
  now = { phase, stage, percent, zen, average, total, best };
  file = null;
  turn++;
  badge();
  share.classList.remove('on');
  if (asked) sorry();
  else if (said) say(share.textContent, 1000);
  if (phase === 1) worker();
  if (phase === 2 || phase === 4 || phase === 5) offer(turn, 1500);
}

/** @param {string} hash @param {string} renderer @param {Float64Array} data */
export function stats(hash, renderer, data) {
  const [
    fps,
    frameMs,
    cpuMs,
    gameMs,
    instances,
    time,
    phase,
    stage,
    percent,
    ready,
    quality,
    x,
    y,
    intro,
    timeLeft,
    charge,
    dash,
    device,
    zen,
    kills,
    zenTotal,
    zenBest,
    palette,
    style,
    average,
    nextIn,
    choice,
    swarm,
    health,
    paused,
    pick,
    switches,
  ] = data;
  window.swarmStats = {
    fps,
    frameMs,
    cpuMs,
    gameMs,
    instances,
    hash,
    renderer,
    time,
    phase,
    stage,
    percent,
    ready: !!ready,
    quality,
    ship: [x, y],
    intro,
    timeLeft,
    charge,
    dash,
    device: ['computer', 'touch', 'gamepad'][device],
    mode: zen ? 'zen' : 'stages',
    kills,
    zenTotal,
    zenBest,
    palette,
    style,
    average,
    nextIn,
    choice,
    swarm,
    health,
    paused: !!paused,
    pick,
    off: ['music', 'sound', 'shake'].filter((_, i) => (switches >> i) & 1),
  };
}

// Never retain a view into wasm memory. The next animation frame takes one
// snapshot of pointer state. Wake on blur and pagehide too, even without frames.
// Indices shared with App.web: mouse (0–3), stick and buttons (4–13),
// mouse seen and tap (14–16), pause target and tap (17–20), safe area
// (21–22), visibility (23). The final three are save, width and height.
const input = new Float32Array(27);
let wake;
function away(hidden, save) {
  input[23] = hidden ? 1 : 0;
  if (save) input[24] = 1;
  if (wake) wake();
}
/** @param {number} fw @param {number} fh @param {Float32Array} corner @returns {Promise<Float32Array>} */
export function nextFrame(fw, fh, corner) {
  input.set(corner, 17);
  return new Promise((resolve) => {
    const id = requestAnimationFrame(deliver);
    function deliver() {
      wake = null;
      cancelAnimationFrame(id);
      const d = Math.min(window.devicePixelRatio || 1, 2),
        c = $('canvas');
      let W = fw || Math.round(c.clientWidth * d),
        H = fh || Math.round(c.clientHeight * d);
      const k = Math.min(1, Math.sqrt(4.2e6 / (W * H)));
      W = Math.max(16, Math.round(W * k));
      H = Math.max(16, Math.round(H * k)); // at most about 1440p
      if (c.width !== W || c.height !== H) {
        c.width = W;
        c.height = H;
      }
      input[25] = W;
      input[26] = H;
      resolve(input.slice());
      input[3] = input[7] = input[8] = input[20] = input[24] = 0;
    }
    wake = deliver;
  });
}

/** @returns {void} */
export function setup() {
  // raylib's Web Audio backend installs touchend and click handlers.
  // A keyboard player may never click.
  window.addEventListener('keydown', () => window.miniaudio?.unlock(), { once: true });
  $('full').onclick = async () => {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else await document.documentElement.requestFullscreen();
    } catch {
      /* The browser may deny fullscreen inside a frame. */
    }
    $('canvas').focus();
  };
  $('load').classList.add('done');
  $('canvas').focus();
  // Pointer events for mouse and touch: left half steers, right half charges, a second finger there or the button dashes.
  const c = $('canvas'),
    fingers = new Map();
  const pos = (e) => {
    const r = c.getBoundingClientRect();
    return [((e.clientX - r.left) * c.width) / r.width, ((e.clientY - r.top) * c.height) / r.height];
  };
  const refresh = () => {
    const a = input;
    let stick = null,
      fire = 0;
    for (const f of fingers.values()) {
      if (f.role === 's') stick = f;
      if (f.role === 'f') fire = 1;
    }
    a[6] = fire;
    a[13] = stick ? 1 : 0;
    if (stick) {
      const R = 8 * Math.min(c.height / 100, c.width / 82);
      let dx = stick.x - stick.ox,
        dy = stick.y - stick.oy;
      const l = Math.hypot(dx, dy) || 1,
        k = Math.min(1, l / R);
      if (l > R * 1.6) {
        stick.ox += dx * (1 - (R * 1.6) / l);
        stick.oy += dy * (1 - (R * 1.6) / l);
      }
      const m = k < 0.15 ? 0 : k;
      a[4] = (dx / l) * m;
      a[5] = (-dy / l) * m;
      a[9] = stick.ox;
      a[10] = stick.oy;
      a[11] = stick.ox + (dx / l) * k * R;
      a[12] = stick.oy + (dy / l) * k * R;
    } else {
      a[4] = 0;
      a[5] = 0;
    }
  };
  if (matchMedia('(pointer: coarse)').matches && matchMedia('(hover: none)').matches) input[8] = 1; // a phone, before any touch
  c.addEventListener('pointerdown', (e) => {
    e.preventDefault();
    c.focus();
    try {
      c.setPointerCapture(e.pointerId);
    } catch (x) {}
    const [x, y] = pos(e),
      a = input;
    if (e.pointerType !== 'mouse' && Math.abs(x - a[17]) < a[19] && Math.abs(y - a[18]) < a[19]) {
      a[8] = 1;
      fingers.set(e.pointerId, { role: 'x', x, y, ox: x, oy: y });
      return;
    }
    a[3] = 1;
    a[15] = x;
    a[16] = y;
    if (e.pointerType === 'mouse') {
      a[0] = x;
      a[1] = y;
      a[2] = e.buttons;
      a[14] = 1;
      a[8] = 2;
      return;
    }
    a[8] = 1;
    const U = Math.min(c.height / 100, c.width / 82),
      tall = c.height > c.width * 1.1,
      bx = c.width - U * 10,
      by = c.height - U * (tall ? 34 : 28);
    let role = x < c.width / 2 ? 's' : 'f';
    for (const f of fingers.values()) if (f.role === role) role = 'd';
    if (Math.hypot(x - bx, y - by) < U * 8) role = 'd';
    if (role === 'd') a[7] = 1;
    fingers.set(e.pointerId, { role, x, y, ox: x, oy: y });
    refresh();
  });
  c.addEventListener('pointermove', (e) => {
    const [x, y] = pos(e),
      a = input;
    if (e.pointerType === 'mouse') {
      a[0] = x;
      a[1] = y;
      a[2] = e.buttons;
      a[14] = 1;
      a[8] = 2;
      return;
    }
    const f = fingers.get(e.pointerId);
    if (f) {
      f.x = x;
      f.y = y;
      refresh();
    }
  });
  const up = (e) => {
    if (e.pointerType === 'mouse') {
      input[2] = e.buttons;
      return;
    }
    const f = fingers.get(e.pointerId),
      a = input;
    if (
      f &&
      f.role === 'x' &&
      e.type === 'pointerup' &&
      Math.abs(f.x - a[17]) < a[19] &&
      Math.abs(f.y - a[18]) < a[19]
    )
      a[20] = 1;
    fingers.delete(e.pointerId);
    refresh();
  };
  c.addEventListener('pointerup', up);
  c.addEventListener('pointercancel', up);
  c.addEventListener('contextmenu', (e) => e.preventDefault());
  window.addEventListener('blur', () => {
    input[2] = 0;
    fingers.clear();
    refresh();
    away(true, false);
  });
  window.addEventListener('focus', () => away(false, false));
  window.addEventListener('pagehide', () => away(true, true));
  document.addEventListener('visibilitychange', () => {
    away(document.hidden, document.hidden);
  });
  const notch = () => {
    const s = getComputedStyle(document.documentElement),
      k = c.width / Math.max(1, c.clientWidth);
    input[21] = (parseFloat(s.getPropertyValue('--left')) || 0) * k;
    input[22] = (parseFloat(s.getPropertyValue('--top')) || 0) * k;
  };
  setTimeout(notch, 0);
  window.addEventListener('resize', () => setTimeout(notch, 100));
}

// Share only a picture from the current result.
var now = { phase: 0, stage: 1, percent: 0, zen: 0, average: 0, total: 0, best: 0 },
  share = $('share'),
  LABEL = share.textContent,
  said = 0;
var file = null,
  asked = 0,
  turn = 0,
  BIG = 1.5e6; // the picture of this result, as soon as there is one; asked: pressed before that; turn: counts the results
// The button comes with the picture, so that a press always finds it ready; without one it comes all the same, and says what is wrong.
function offer(of, ms) {
  setTimeout(function () {
    if (turn !== of) return;
    share.classList.add('on');
    if (!said) share.textContent = LABEL;
  }, ms);
}
function say(what, ms) {
  share.textContent = what;
  share.classList.add('said');
  clearTimeout(said);
  said = setTimeout(function () {
    said = 0;
    share.classList.remove('said');
    if (asked) sorry();
    else if (share.classList.contains('on')) share.textContent = LABEL;
  }, ms);
}
function sorry() {
  asked = 0;
  say('Could not make the picture', 2500);
}
let isPaused = false;
function badge() {
  $('full').classList.toggle('on', document.fullscreenEnabled && (now.phase === 0 || isPaused));
  $('made').classList.toggle('on', now.phase === 0 || isPaused);
}

// Pixels to a file, in a worker where it can: compressing takes a few frames' time.
function encode(px, w, h, done) {
  var c = document.createElement('canvas');
  c.width = w;
  c.height = h;
  try {
    c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(px.buffer), w, h), 0, 0);
    c.toBlob(function (b) {
      if (b && b.size <= BIG) done(b);
      else c.toBlob(done, 'image/jpeg', 0.92);
    }, 'image/png');
  } catch (e) {
    done(null);
  }
}
function work(e) {
  var d = e.data,
    c;
  function send(b) {
    postMessage({ blob: b, of: d.of });
  }
  try {
    c = new OffscreenCanvas(d.w, d.h);
    c.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(d.px.buffer), d.w, d.h), 0, 0);
  } catch (x) {
    return send(null);
  }
  c.convertToBlob({ type: 'image/png' })
    .then(function (b) {
      return b.size <= d.big ? b : c.convertToBlob({ type: 'image/jpeg', quality: 0.92 });
    })
    .then(send, function () {
      send(null);
    });
}
var job = null,
  reply = null; // made before the first result, so that starting it costs no frame there
function worker() {
  if (!window.Worker || !window.OffscreenCanvas) return null;
  if (job === null)
    try {
      job = new Worker(URL.createObjectURL(new Blob(['onmessage = ' + work], { type: 'text/javascript' })));
      job.onmessage = function (e) {
        if (reply) reply(e.data);
      };
      job.onerror = function () {
        job = false;
        if (reply) reply({ blob: null, of: 0 });
      };
    } catch (e) {
      job = false;
    }
  return job || null;
}
window.swarmPicture = function (px, w, h) {
  var of = turn,
    by = worker();
  function done(b) {
    reply = null;
    if (turn !== of) return;
    if (b)
      file = new File([b], b.type === 'image/png' ? 'kovageddon.png' : 'kovageddon.jpg', { type: b.type });
    offer(of, 0);
    if (asked) {
      asked = 0;
      if (file) give();
      else sorry();
    }
  }
  if (!by) return encode(px, w, h, done);
  reply = function (m) {
    if (m.of && m.of !== of) return;
    reply = null;
    if (m.blob) done(m.blob);
    else encode(px, w, h, done);
  }; // of: an older picture's answer
  by.postMessage({ px: px, w: w, h: h, big: BIG, of: of });
};
function whole(n) {
  return Math.round(n).toLocaleString('en-US');
}
function text() {
  if (now.zen) return 'Kovageddon Zen: ' + whole(now.total) + ' kills, best blast ' + whole(now.best);
  return (
    'Kovageddon: ' +
    (now.average > 0
      ? '8/8, ' + now.average.toFixed(1) + '% average'
      : 'stage ' + now.stage + ', ' + now.percent.toFixed(1) + '% with one blast')
  );
}
window.swarmShareText = text;
function url() {
  return location.origin + location.pathname;
}
function download(f) {
  try {
    var a = document.createElement('a'),
      link = URL.createObjectURL(f);
    a.href = link;
    a.download = f.name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(function () {
      URL.revokeObjectURL(link);
    }, 60000);
    say('Saved!', 2500);
  } catch (e) {
    sorry();
  }
}
function give() {
  var f = file,
    data = { files: [f], text: text(), url: url() },
    can = false;
  if (matchMedia('(pointer: coarse)').matches)
    try {
      can = !!navigator.share && navigator.canShare(data);
    } catch (e) {} // a computer's share sheet, where there is one, leads nowhere
  if (!can) return download(f);
  try {
    navigator.share(data).catch(function (e) {
      if (!e || e.name !== 'AbortError') download(f);
    });
  } catch (e) {
    download(f);
  }
}
share.addEventListener('click', function () {
  $('canvas').focus();
  if (file) give();
  else if (!asked) {
    asked = 1;
    say('One moment', 4000);
  }
});
