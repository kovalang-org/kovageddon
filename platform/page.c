#ifdef __EMSCRIPTEN__
#include <emscripten.h>
typedef struct App App;
App *page_new(void);
void page_frame(App *);
void page_keep(App *);
void page_away(App *, int);
static App *app;
EMSCRIPTEN_KEEPALIVE void swarm_keep(void) { page_keep(app); }
EMSCRIPTEN_KEEPALIVE void swarm_away(int away) { page_away(app, away); }
static void frame(void) { page_frame(app); }
void page_start(void) {
    app = page_new();
    emscripten_set_main_loop(frame, 0, 0);
}
EM_JS(void, web_pack_read, (unsigned char *to, int n), { GLctx.getBufferSubData(GLctx.PIXEL_PACK_BUFFER, 0, HEAPU8, to, n); });
EM_JS(int, web_load, (double *d), { try { ['best', 'average', 'zen', 'zenbest', 'off'].forEach((k, i) => { HEAPF64[(d >> 3) + i] = parseFloat(localStorage.getItem('swarm.' + k)) || 0; }); return 1; } catch (e) { return 0; } });
EM_JS(int, web_store, (const double *d), { try { ['best', 'average', 'zen', 'zenbest', 'off'].forEach((k, i) => { const x = HEAPF64[(d >> 3) + i]; if (x > 0) localStorage.setItem('swarm.' + k, x); }); return 1; } catch (e) { return 0; } });
EM_JS(void, web_cursor, (int hand), { const v = hand ? 'pointer' : 'crosshair'; if (Module.canvas.style.cursor !== v) Module.canvas.style.cursor = v; });
EM_JS(void, web_picture, (const unsigned char *px, int w, int h), { if (window.swarmPicture) window.swarmPicture(HEAPU8.slice(px, px + w*h*4), w, h); });
EM_JS(void, web_setup, (float *p), {
    // Pointer events for mouse and touch: left half steers, right half charges, a second finger there or the button dashes.
    const c = Module.canvas, F = p >> 2, fingers = new Map(); let W = 1, H = 1; const h = () => HEAPF32;
    const pos = e => { const r = c.getBoundingClientRect(); return [(e.clientX - r.left)*c.width/r.width, (e.clientY - r.top)*c.height/r.height]; };
    const refresh = () => {
        const a = h(); let stick = null, fire = 0;
        for (const f of fingers.values()) { if (f.role === 's') stick = f; if (f.role === 'f') fire = 1; }
        a[F+6] = fire; a[F+13] = stick ? 1 : 0;
        if (stick) { const R = 8*Math.min(c.height/100, c.width/82); let dx = stick.x - stick.ox, dy = stick.y - stick.oy; const l = Math.hypot(dx, dy) || 1, k = Math.min(1, l/R); if (l > R*1.6) { stick.ox += dx*(1 - R*1.6/l); stick.oy += dy*(1 - R*1.6/l); }
            const m = k < 0.15 ? 0 : k; a[F+4] = dx/l*m; a[F+5] = -dy/l*m; a[F+9] = stick.ox; a[F+10] = stick.oy; a[F+11] = stick.ox + dx/l*k*R; a[F+12] = stick.oy + dy/l*k*R; }
        else { a[F+4] = 0; a[F+5] = 0; }
    };
    if (matchMedia('(pointer: coarse)').matches && matchMedia('(hover: none)').matches) h()[F+8] = 1;   // a phone, before any touch
    c.addEventListener('pointerdown', e => { e.preventDefault(); c.focus(); try { c.setPointerCapture(e.pointerId); } catch (x) {} const [x, y] = pos(e), a = h();
        if (e.pointerType !== 'mouse' && Math.abs(x - a[F+17]) < a[F+19] && Math.abs(y - a[F+18]) < a[F+19]) { a[F+8] = 1; fingers.set(e.pointerId, { role: 'x', x, y, ox: x, oy: y }); return; }
        a[F+3] = 1; a[F+15] = x; a[F+16] = y;
        if (e.pointerType === 'mouse') { a[F] = x; a[F+1] = y; a[F+2] = e.buttons; a[F+14] = 1; a[F+8] = 2; return; }
        a[F+8] = 1; const U = Math.min(c.height/100, c.width/82), tall = c.height > c.width*1.1, bx = c.width - U*10, by = c.height - U*(tall ? 34 : 28); let role = x < c.width/2 ? 's' : 'f';
        for (const f of fingers.values()) if (f.role === role) role = 'd';
        if (Math.hypot(x - bx, y - by) < U*8) role = 'd';
        if (role === 'd') a[F+7] = 1; fingers.set(e.pointerId, { role, x, y, ox: x, oy: y }); refresh(); });
    c.addEventListener('pointermove', e => { const [x, y] = pos(e), a = h(); if (e.pointerType === 'mouse') { a[F] = x; a[F+1] = y; a[F+2] = e.buttons; a[F+14] = 1; a[F+8] = 2; return; } const f = fingers.get(e.pointerId); if (f) { f.x = x; f.y = y; refresh(); } });
    const up = e => { if (e.pointerType === 'mouse') { h()[F+2] = e.buttons; return; } const f = fingers.get(e.pointerId), a = h(); if (f && f.role === 'x' && e.type === 'pointerup' && Math.abs(f.x - a[F+17]) < a[F+19] && Math.abs(f.y - a[F+18]) < a[F+19]) a[F+20] = 1; fingers.delete(e.pointerId); refresh(); };
    c.addEventListener('pointerup', up); c.addEventListener('pointercancel', up); c.addEventListener('contextmenu', e => e.preventDefault());
    window.addEventListener('blur', () => { _swarm_away(1); h()[F+2] = 0; fingers.clear(); refresh(); }); window.addEventListener('focus', () => _swarm_away(0));
    window.addEventListener('pagehide', () => _swarm_keep()); document.addEventListener('visibilitychange', () => { _swarm_away(document.hidden ? 1 : 0); if (document.hidden) _swarm_keep(); });
    const notch = () => { const s = getComputedStyle(document.documentElement), k = c.width/Math.max(1, c.clientWidth); h()[F+21] = (parseFloat(s.getPropertyValue('--left')) || 0)*k; h()[F+22] = (parseFloat(s.getPropertyValue('--top')) || 0)*k; };
    setTimeout(notch, 0); window.addEventListener('resize', () => setTimeout(notch, 100));
});
EM_JS(void, web_size, (int *w, int *h, int fw, int fh), {
    const d = Math.min(window.devicePixelRatio || 1, 2), c = Module.canvas; let W = fw || Math.round(c.clientWidth*d), H = fh || Math.round(c.clientHeight*d);
    const k = Math.min(1, Math.sqrt(4.2e6/(W*H))); W = Math.max(16, Math.round(W*k)); H = Math.max(16, Math.round(H*k));   // at most about 1440p
    if (c.width !== W || c.height !== H) { c.width = W; c.height = H; } HEAP32[w >> 2] = W; HEAP32[h >> 2] = H;
});
EM_JS(void, web_stats, (double fps, double ms, double cpu, double game, int n, const char *hash, const char *desc, double time, int phase, int stage, double pct, int ready, int quality, double sx, double sy, double intro, double left, double charge, double dash, int device, const double *more), {
    const m = more >> 3, x = HEAPF64;
    window.swarmStats = { fps, frameMs: ms, cpuMs: cpu, gameMs: game, instances: n, hash: UTF8ToString(hash), renderer: UTF8ToString(desc), time, phase, stage, percent: pct, ready: !!ready, quality, ship: [sx, sy], intro, timeLeft: left, charge, dash, device: ['computer', 'touch', 'gamepad'][device],
        mode: x[m] ? 'zen' : 'stages', kills: x[m+1], zenTotal: x[m+2], zenBest: x[m+3], palette: x[m+4], style: x[m+5], average: x[m+6], nextIn: x[m+7], choice: x[m+8], swarm: x[m+9], health: x[m+10], paused: !!x[m+11], pick: x[m+12], off: ['music', 'sound', 'shake'].filter((_, i) => x[m+13] >> i & 1) };
});
EM_JS(void, web_phase, (int phase, int stage, double pct, int zen, double average, double total, double best), { if (window.swarmPhase) window.swarmPhase(phase, stage, pct, zen, average, total, best); });
EM_JS(int, web_reduced, (void), { return matchMedia('(prefers-reduced-motion: reduce)').matches; });
EM_JS(void, web_ready, (void), { if (window.swarmReady) window.swarmReady(); });
EM_JS(void, web_pause, (int on), { if (window.swarmPaused) window.swarmPaused(on); });
EM_JS(const char *, web_args, (void), { return stringToNewUTF8(window.gameArgs.join(' ')); });

#else
void page_start(void) {}
void web_pack_read(unsigned char *to, int n) {  }
int web_load(double *d) { return 0; }
int web_store(const double *d) { return 0; }
void web_cursor(int hand) {  }
void web_picture(const unsigned char *px, int w, int h) {  }
void web_setup(float *p) {  }
void web_size(int *w, int *h, int fw, int fh) {  }
void web_stats(double fps, double ms, double cpu, double game, int n, const char *hash, const char *desc, double time, int phase, int stage, double pct, int ready, int quality, double sx, double sy, double intro, double left, double charge, double dash, int device, const double *more) {  }
void web_phase(int phase, int stage, double pct, int zen, double average, double total, double best) {  }
int web_reduced(void) { return 0; }
void web_ready(void) {  }
void web_pause(int on) {  }
const char * web_args(void) { return 0; }
#endif
