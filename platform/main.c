// The window, the loop, input, saved best score and the test hooks. C owns the loop and calls the game.
#include "raylib.h"
#include "gl.h"
#include "swarm_api.h"
#include "render.h"
#include "hud.h"
#include "audio.h"
#include "fx.h"
#include "world.h"
#include "picture.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#else
#include <sys/stat.h>
#endif

#ifdef __EMSCRIPTEN__
void write_png(unsigned char *px,const char *path,int w,int h) {}
#endif
World world;
static char description[512];
void describe_gpu(const char *s) { snprintf(description,sizeof description,"%s",s); }
static double render_ms[10];
void swarm_time(Presentation*,double*,size_t);
void swarm_plane(Presentation*,float,float,float*,size_t);
void swarm_trails(Presentation*);
void swarm_screen(Presentation*,const void*,int,int,int,const float*,size_t,bool,bool);
void swarm_png(Presentation*,const char*);
#ifdef __EMSCRIPTEN__
EM_JS(void, web_pack_read, (unsigned char *to, int n), { GLctx.getBufferSubData(GLctx.PIXEL_PACK_BUFFER, 0, HEAPU8, to, n); });
#endif
FxOut fx;
float fx_detail = 1;
static Presentation *presentation;

#define MAX_INST 40000
#define MAX_EV 8192
#define HOLD 0.075f             // the breath between letting go and the burst

static struct {
    swarm_game *game; uint64_t seed;
    float inst[MAX_INST*SWARM_INSTANCE_FLOATS], draw[(MAX_INST + 8000)*INST], ev[MAX_EV*SWARM_EVENT_FLOATS], held[MAX_EV*SWARM_EVENT_FLOATS], hud[SWARM_HUD_FLOATS];
    int inst_n, draw_n, held_n; HudSeg segs[HUD_MAX_SEGS]; int seg_n;
    float time, hold, drain, flash, flash_gap; int phase; float phase_t;
    bool paused, muted, fire_lock, dash_lock, audio_ok; float start_t; int device;
    bool mouse, mouse_any; float mouse_x, mouse_y, ship_x, ship_y, key_x, key_y;   // steering: the pointer until a key is pressed, and back
    float intro, wide, wide_from, tick; bool no_intro; int foes; float rank[MAX_INST]; bool growing[MAX_INST];   // intro: seconds left; wide: 1 when all of the arena is in view
    int quality, best_stage, view_w, view_h; float best_pct; bool new_best, fixed_quality;
    double cpu_ms, frame_ms, game_ms; int frames;
    double fps, fps_t, fps_worst, blast_ms, blast_fps, blast_worst; bool fps_on;     // the counter
    // test hooks
    const char *shot, *frames_dir, *wav, *result; float at[32]; int at_n, at_i; int stage; bool auto_play, title, offline, sized, card, perf; float look[4]; int w, h, bench, press_n; float press[16];
    FILE *wavf; float peak; double pcm_done; long pcm_n; float wavbuf[8192];
    float web[24];              // written by the page's pointer handlers
    const IntroTimes *times; bool fresh;                             // fresh: a round was started outside swarm_frame, so take exactly one step
    int choice, nav, zen; bool seeded; float corner_t;               // title: the choice and the last push towards it; corner_t: how long a click on the pause button has been down
    int pick, off; uint32_t sent; bool kept, away, hidden, off_new;                        // pause: its choice; the buttons the game saw last; a charge it holds for the player; the page or window is not in front
                                                                     // off: OFF_*, saved once the player has touched a switch
    double zen_total, zen_unsaved, zen_best, zen_before; float zen_seen, best_average;   // all visits together; before: the best when this blast began
} A;

#ifdef __EMSCRIPTEN__
static double now_ms(void) { return emscripten_get_now(); }
#else
static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec*1e3 + (double)t.tv_nsec/1e6; }
#endif
static float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }

// ---- saved scores
typedef struct { int stage; double pct, average, zen, zen_best; int off; } Save;   // off: 8 + OFF_*, or 0 when never set
#ifdef __EMSCRIPTEN__
EM_JS(int, web_load, (double *d), { try { ['best', 'average', 'zen', 'zenbest', 'off'].forEach((k, i) => { HEAPF64[(d >> 3) + i] = parseFloat(localStorage.getItem('swarm.' + k)) || 0; }); return 1; } catch (e) { return 0; } });
EM_JS(int, web_store, (const double *d), { try { ['best', 'average', 'zen', 'zenbest', 'off'].forEach((k, i) => { const x = HEAPF64[(d >> 3) + i]; if (x > 0) localStorage.setItem('swarm.' + k, x); }); return 1; } catch (e) { return 0; } });
static bool save_read(Save *v) {
    double d[5]; if (!web_load(d)) return false;
    v->stage = (int)(d[0]/1000); v->pct = d[0] - v->stage*1000.0; v->average = d[1]; v->zen = d[2]; v->zen_best = d[3]; v->off = (int)d[4]; return true;
}
static bool save_write(const Save *v) { double d[5] = { v->stage*1000.0 + v->pct, v->average, v->zen, v->zen_best, v->off }; return web_store(d); }
#else
// macOS: ~/Library/Application Support/Kovageddon. Windows: %APPDATA%/Kovageddon. Elsewhere $XDG_DATA_HOME or ~/.local/share.
// The file and the page's keys keep the name the game had at first, so that no score is lost.
static const char *save_path(const char *end) {
    static char p[1024]; const char *x = getenv("XDG_DATA_HOME"), *h = getenv("HOME"); if (!h) h = "."; (void)x;
#if defined(__APPLE__)
    snprintf(p, sizeof p, "%s/Library/Application Support/Kovageddon", h); mkdir(p, 0755); snprintf(p, sizeof p, "%s/Library/Application Support/Kovageddon/swarm-best%s", h, end);
#elif defined(_WIN32)
    x = getenv("APPDATA"); snprintf(p, sizeof p, "%s/Kovageddon", x ? x : "."); mkdir(p); snprintf(p, sizeof p, "%s/Kovageddon/swarm-best%s", x ? x : ".", end);
#else
    if (x && *x) snprintf(p, sizeof p, "%s/swarm-best%s", x, end); else snprintf(p, sizeof p, "%s/.local/share/swarm-best%s", h, end);
#endif
    return p;
}
static bool save_read(Save *v) {     // the first line is all that older versions wrote
    FILE *f = fopen(save_path(""), "r");
#ifdef __APPLE__
    if (!f) { char old[1024]; snprintf(old, sizeof old, "%s/.local/share/swarm-best", getenv("HOME") ? getenv("HOME") : "."); f = fopen(old, "r"); }   // where it was at first
#endif
    if (!f) return true;
    if (fscanf(f, "%d %lf", &v->stage, &v->pct) != 2) v->stage = 0;
    else if (fscanf(f, "%lf %lf %lf", &v->average, &v->zen, &v->zen_best) != 3) v->average = v->zen = v->zen_best = 0;
    else if (fscanf(f, "%d", &v->off) != 1) v->off = 0;
    fclose(f); return true;
}
static bool save_write(const Save *v) {
    char tmp[1024]; snprintf(tmp, sizeof tmp, "%s", save_path(".new")); FILE *f = fopen(tmp, "w"); if (!f) return false;
    bool ok = fprintf(f, "%d %.3f\n%.3f %.0f %.0f\n%d\n", v->stage, v->pct, v->average, v->zen, v->zen_best, v->off) > 0; ok = !fclose(f) && ok;
    return ok && !rename(tmp, save_path(""));
}
#endif
// What is stored may have grown in another tab: add to it, never write over it.
static void save(void) {
    if (A.offline || A.at_n || A.auto_play || A.bench) return;
    Save v = {0}; if (!save_read(&v)) return;                        // no storage: the scores last as long as the page
    if (A.best_stage > v.stage || (A.best_stage == v.stage && A.best_pct > v.pct)) { v.stage = A.best_stage; v.pct = A.best_pct; }
    v.average = fmax(v.average, A.best_average); v.zen += A.zen_unsaved; v.zen_best = fmax(v.zen_best, A.zen_best);
    if (A.off_new) v.off = 8 | A.off;
    if (!save_write(&v)) return;
    if (v.off) A.off = v.off & 7;
    A.off_new = false;
    A.best_stage = v.stage; A.best_pct = (float)v.pct; A.best_average = (float)v.average; A.zen_total = v.zen; A.zen_unsaved = 0; A.zen_best = v.zen_best;
}

// ---- Zen, pausing, and the way out of both modes
static bool is_zen(void) { return A.hud[SWARM_HUD_MODE] == SWARM_MODE_ZEN; }
static uint64_t any_seed(void) {
#ifdef __EMSCRIPTEN__
    return (uint64_t)(EM_ASM_DOUBLE({ return Math.random(); })*9007199254740992.0);
#else
    struct timespec t; clock_gettime(CLOCK_REALTIME, &t); return (uint64_t)t.tv_sec*1000000007u ^ (uint64_t)t.tv_nsec << 20;
#endif
}
static void zen_begin(uint64_t seed, int round) { swarm_start_zen(A.game, seed, (uint32_t)(round < 1 ? 1 : round)); A.zen_seen = 0; A.fresh = true; }
// The chain's own count is small and exact, however large the total gets.
static void zen_count(void) {
    int phase = (int)A.hud[SWARM_HUD_PHASE]; float c = A.hud[SWARM_HUD_CHAIN];
    if (!is_zen() || (phase != SWARM_PHASE_CHAIN && phase != SWARM_PHASE_CLEARED)) { A.zen_seen = 0; A.zen_before = A.zen_best; return; }
    if (c > A.zen_seen) { A.zen_total += c - A.zen_seen; A.zen_unsaved += c - A.zen_seen; A.zen_seen = c; }
    if (phase == SWARM_PHASE_CLEARED && c > A.zen_best) A.zen_best = c;
}
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void swarm_keep(void) { A.zen_best = fmax(A.zen_best, A.zen_seen); save(); }   // the page may be going away, also in mid-chain
static void sound_set(void) { audio_mute(A.muted || A.hidden); audio_levels(!(A.off & OFF_MUSIC), !(A.off & OFF_SOUND)); }
static void pause_set(bool on) {
    if (on == A.paused) return;
    // To the game, letting go of a charge fires it. So a charge outlives the pause: it is held for the player until the next press takes it over.
    if (on) { A.pick = 0; A.corner_t = 0; A.kept = (A.sent & SWARM_BTN_FIRE) != 0; } else A.fire_lock = A.dash_lock = true;
#ifdef __EMSCRIPTEN__
    EM_ASM({ if (window.swarmPaused) window.swarmPaused($0); }, on);
#endif
    A.paused = on; A.hidden &= on; sound_set(); if (on) audio_state(0, 0, 0, 0);   // the title's quieter music, so that its switch is heard
}
// Out of sight, a round that is being played waits. A result does not need to, but what follows it does.
static void pause_away(void) {
    int p = (int)A.hud[SWARM_HUD_PHASE]; if (!A.away || A.offline || A.at_n || A.bench || A.auto_play || (p != SWARM_PHASE_HERD && p != SWARM_PHASE_CHAIN)) return;
    pause_set(true); A.away = false;
}
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE void swarm_away(int away) { A.away = A.hidden = away; sound_set(); pause_away(); }   // at once: a hidden page gets no more frames
#endif
static void leave(void) {
    swarm_keep(); A.choice = is_zen(); swarm_title(A.game); swarm_hud(A.game, A.hud, SWARM_HUD_FLOATS);
    A.hold = A.intro = A.wide = A.start_t = A.corner_t = 0; A.held_n = 0; A.kept = false; pause_set(false); A.fire_lock = A.dash_lock = true; audio_play(SND_TICK, .5f, .7f, 0, 0);
}
static bool inside(HudBox b, float x, float y) { return x >= b.x && y >= b.y && x < b.x + b.w && y < b.y + b.h; }
static void switch_flip(int bit) { A.off ^= bit; A.off_new = true; sound_set(); save(); audio_play(SND_TICK, .5f, A.off & bit ? .8f : 1.3f, 0, 0); }
static void choose(int i) { int *c = A.paused ? &A.pick : &A.choice; if (i != *c) audio_play(SND_TICK, .35f, 1.2f, 0, 0); *c = i; }

// ---- input
#ifdef __EMSCRIPTEN__
EM_JS(void, web_cursor, (int hand), { const v = hand ? 'pointer' : 'crosshair'; if (Module.canvas.style.cursor !== v) Module.canvas.style.cursor = v; });
#else
static void web_cursor(bool hand) { static bool was; if (hand != was) SetMouseCursor(hand ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT); was = hand; }
#endif
typedef struct { float mx, my, ax, ay; uint32_t btn; bool any, press; } Input;   // press: something went down in this frame
// Eight key directions become curves: the heading swings round to the keys instead of jumping there. From a standstill, and
// for a turn straight back, it goes at once, so keys never feel late.
static void steer_keys(float x, float y, float dt) {
    float want = sqrtf(x*x + y*y), have = sqrtf(A.key_x*A.key_x + A.key_y*A.key_y);
    if (want < .1f) { A.key_x = A.key_y = 0; return; }
    float to = atan2f(y, x), from = have < .1f ? to : atan2f(A.key_y, A.key_x), turn = remainderf(to - from, 2*PI);
    if (fabsf(turn) < 2.6f) to = from + clampf(turn, -5.5f*dt, 5.5f*dt);
    A.key_x = cosf(to); A.key_y = sinf(to);
}
// The ship flies to the pointer: any angle, slower when close, still on top of it. The distance that means full speed is
// the same on the screen at every zoom.
static void steer_mouse(float ax, float ay, float *x, float *y) {
    float dx = ax - A.ship_x, dy = ay - A.ship_y, d = sqrtf(dx*dx + dy*dy), z = clampf(A.hud[SWARM_HUD_CAM_ZOOM], .25f, 1.2f);
    float k = clampf((d*z - .7f)/5.5f, 0, 1); *x = d > .01f ? dx/d*k : 0; *y = d > .01f ? dy/d*k : 0;
}

static Input read_input(float px, float py, float dt) {
    Input in = {0}; int phase = (int)A.hud[SWARM_HUD_PHASE]; bool menu = phase != SWARM_PHASE_HERD && phase != SWARM_PHASE_CHAIN;
    bool fire = false, go = false, dash = false, tap = false, stop = false; float sx = 0, sy = 0; const bool title = phase == SWARM_PHASE_TITLE;
#ifndef __EMSCRIPTEN__
    static bool seen; if (IsWindowFocused()) seen = true;
    A.away = seen && !IsWindowFocused(); if (A.away != A.hidden) { A.hidden = A.away; sound_set(); }
#endif
    pause_away(); const bool choosing = title || A.paused;
    if (A.web[8] > 0) { A.device = A.web[8] > 1 ? DEVICE_COMPUTER : DEVICE_TOUCH; A.web[8] = 0; }
    if (!A.offline) {
        sx = (float)(IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) - (float)(IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT));
        sy = (float)(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) - (float)(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN));
        if (sx != 0 || sy != 0) A.mouse = false;
        if (choosing) A.key_x = A.key_y = 0;                         // no curves between choices
        steer_keys(sx, sy, dt); sx = A.key_x; sy = A.key_y;
        fire = IsKeyDown(KEY_SPACE); dash = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
        go = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R);
        for (int k; (k = GetKeyPressed()) != 0; ) if (k != KEY_M && k != KEY_F && k != KEY_P && k != KEY_ESCAPE && k != KEY_F11) { in.press = true; A.device = DEVICE_COMPUTER; }
        if (IsKeyPressed(KEY_F)) A.fps_on = !A.fps_on;
        if (IsKeyPressed(KEY_M)) { A.muted = !A.muted; sound_set(); }
        stop = IsKeyPressed(KEY_P) || IsKeyPressed(KEY_ESCAPE);
        bool pads = false;
        for (int p = 0; p < 4; p++) if (IsGamepadAvailable(p)) {
            pads = true; for (int b = GAMEPAD_BUTTON_LEFT_FACE_UP; b <= GAMEPAD_BUTTON_RIGHT_THUMB; b++) if (IsGamepadButtonPressed(p, b)) { in.press = true; A.device = DEVICE_PAD; }
            float x = GetGamepadAxisMovement(p, GAMEPAD_AXIS_LEFT_X), y = -GetGamepadAxisMovement(p, GAMEPAD_AXIS_LEFT_Y), l = sqrtf(x*x + y*y);
            if (l > .18f) { A.device = DEVICE_PAD; float k = clampf((l - .18f)/.77f, 0, 1)/l; sx += x*k; sy += y*k; }
            sx += (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) - (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_LEFT);
            sy += (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_UP) - (float)IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_FACE_DOWN);
            fire |= IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_TRIGGER_1) || GetGamepadAxisMovement(p, GAMEPAD_AXIS_RIGHT_TRIGGER) > .3f;
            dash |= IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT) || IsGamepadButtonDown(p, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) || IsGamepadButtonDown(p, GAMEPAD_BUTTON_LEFT_TRIGGER_1);
            go |= IsGamepadButtonPressed(p, GAMEPAD_BUTTON_RIGHT_FACE_DOWN) || (title && IsGamepadButtonPressed(p, GAMEPAD_BUTTON_MIDDLE_RIGHT));
            stop |= IsGamepadButtonPressed(p, GAMEPAD_BUTTON_MIDDLE_RIGHT) || IsGamepadButtonPressed(p, GAMEPAD_BUTTON_MIDDLE_LEFT);
        }
        int dx = (sx > .5f) - (sx < -.5f), dy = (sy < -.5f) - (sy > .5f), nav = dx*3 + dy;
        if (choosing && nav && nav != A.nav) choose(swarm_choice_step(A.view_w, A.view_h, A.paused, A.paused ? A.pick : A.choice, dx, dx ? 0 : dy));
        A.nav = nav;
        if (!pads && A.device == DEVICE_PAD) A.device = DEVICE_COMPUTER;
        float ptr_x, ptr_y, tap_x, tap_y; bool held;
#ifdef __EMSCRIPTEN__
        // web: 0,1 pointer  2 mouse buttons  3 presses since last frame  4,5 stick  6 touch fire  7 touch dash  8 the pointer just used: 1 touch, 2 mouse  9..12 stick pixels  13 stick on  14 a mouse has moved
        //      15,16 where the last press was  17..19 the pause button: centre and reach, for fingers  20 a finger let go on it  21,22 lost to a notch, left and top
        float *w = A.web; ptr_x = w[0]; ptr_y = w[1]; int mb = (int)w[2];
        const bool other = fire || w[6] > 0; fire = other || (mb & 1); dash |= (mb & 2) || w[7] > 0; tap = w[3] > 0; tap_x = w[15]; tap_y = w[16]; held = mb & 1; stop |= w[20] > 0; sx += w[4]; sy += w[5]; w[3] = 0; w[7] = 0; w[20] = 0; bool has_mouse = w[14] > 0;
#else
        ptr_x = (float)GetMouseX()*px; ptr_y = (float)GetMouseY()*py; const bool has_mouse = true;
        const bool other = fire; fire |= IsMouseButtonDown(MOUSE_BUTTON_LEFT); dash |= IsMouseButtonDown(MOUSE_BUTTON_RIGHT); held = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
        tap = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_RIGHT); tap_x = ptr_x; tap_y = ptr_y; if (tap) A.device = DEVICE_COMPUTER;
#endif
        (void)px; (void)py;
        // The pause button answers to a short click. Held longer it is a charge like any other, so aiming into the corner is safe.
        HudBox corner; swarm_pause_button(A.view_w, A.view_h, A.web[21], A.web[22], &corner); const bool over = swarm_corner_shown(phase, is_zen(), A.intro > 0, A.paused) && inside(corner, ptr_x, ptr_y);
        if (tap && over && inside(corner, tap_x, tap_y)) { tap = false; A.corner_t = 1e-4f; }
        if (A.corner_t > 0) { if (!held) { stop |= over; A.corner_t = 0; } else if ((A.corner_t += dt) > .35f) A.corner_t = 0; else fire = other; }
        HudBox box[5]; const int boxes = swarm_buttons(A.view_w, A.view_h, A.paused, box); bool on = false;
        if (choosing) {
            for (int i = 0; i < boxes; i++) {
                on |= inside(box[i], ptr_x, ptr_y);
                if (has_mouse && A.mouse_any && fabsf(ptr_x - A.mouse_x) + fabsf(ptr_y - A.mouse_y) > 0 && inside(box[i], ptr_x, ptr_y)) choose(i);
                if (tap && inside(box[i], tap_x, tap_y)) { choose(i); go = true; }
            }
        } else go |= tap;
        in.press |= tap;
        web_cursor(has_mouse && (over || on));
        float plane[2]; swarm_plane(presentation,ptr_x,ptr_y,plane,2); in.ax=plane[0]; in.ay=plane[1];
        if (has_mouse) {
            if (A.mouse_any && fabsf(ptr_x - A.mouse_x) + fabsf(ptr_y - A.mouse_y) > 2) { A.mouse = true; if (A.device == DEVICE_PAD) A.device = DEVICE_COMPUTER; A.key_x = A.key_y = 0; }
            A.mouse_any = true; A.mouse_x = ptr_x; A.mouse_y = ptr_y;
        }
        if (sx != 0 || sy != 0) A.mouse = false;                      // keys, a stick or a thumb take over
        else if (A.mouse && !menu) steer_mouse(in.ax, in.ay, &sx, &sy);
    }
    if (go || tap || fire || dash || sx != 0 || sy != 0) in.any = true;
    if (in.any && A.hidden && !A.away) { A.hidden = false; sound_set(); }
    if (!title && (stop || A.paused)) {                              // nothing pressed here reaches the game
        if (!A.paused) pause_set(true);
        else if (go && A.pick == 1 && !stop) leave();
        else if (go && A.pick > 1 && !stop) switch_flip(1 << (A.pick - 2));
        else if (go || stop) pause_set(false);
        return (Input){ .any = true, .btn = A.kept ? SWARM_BTN_FIRE : 0 };   // also in the frame that resumes
    }
    // A press that starts a round must not also begin the charge, and a held charge must not skip a result.
    if (menu && go && A.phase_t > (phase == SWARM_PHASE_TITLE ? .15f : .45f)) { if (title && A.choice) zen_begin(any_seed(), 1); else A.start_t = .12f; }
    // Nor may one that skips the intro charge or dash, or one held while Zen moves on: what is down when play begins counts from the next press.
    if (A.intro > 0 || menu) A.fire_lock = A.dash_lock = true;
    if (!fire) A.fire_lock = false;
    if (!dash) A.dash_lock = false;
    if (A.fire_lock || menu) fire = false;
    if (A.dash_lock) dash = false;
    if (A.kept) { if (fire || phase != SWARM_PHASE_HERD) A.kept = false; else fire = true; }
    float l = sqrtf(sx*sx + sy*sy); if (l > 1) { sx /= l; sy /= l; }
    in.mx = sx; in.my = sy; in.btn = (fire ? SWARM_BTN_FIRE : 0) | (dash && !menu ? SWARM_BTN_DASH : 0) | (A.start_t > 0 ? SWARM_BTN_START : 0) | (A.auto_play ? SWARM_BTN_AUTO : 0);
    A.sent = in.btn; return in;
}

// ---- events to sound and effects
static void hear(const float *ev, int n, float cam_x) {
    int kills = 0; float kx = 0, pan;
    for (int i = 0; i < n; i++) {
        const float *e = ev + i*4; float s = e[3]; pan = clampf((e[1] - cam_x)/45, -.8f, .8f);
        switch ((int)e[0]) {
            case SWARM_EV_KILL: kills++; kx += pan; break;
            case SWARM_EV_DETONATE: audio_play(SND_BOOM, .95f, 1.12f - .2f*s, 0, 0); break;
            case SWARM_EV_HURT: audio_play(SND_HURT, .6f, 1, pan, 0); break;
            case SWARM_EV_DASH: audio_play(SND_DASH, .5f, 1, pan, 0); break;
            case SWARM_EV_PICKUP: audio_play(SND_PICKUP, .5f, 1, pan, 0); break;
            case SWARM_EV_CHAIN: audio_play(SND_MILESTONE, .35f, powf(2, floorf(s*12)/12), 0, 0); audio_play(SND_BOOM, .30f + .25f*s, 1.5f, pan, 0); break;
            case SWARM_EV_RESULT: { bool ok = (int)A.hud[SWARM_HUD_PHASE] != SWARM_PHASE_FAILED; audio_play(ok ? SND_CLEAR : SND_FAIL, .7f, 1, 0, .1f); break; }
            case SWARM_EV_START: if (A.intro <= 0) audio_play(SND_START, .5f, 1, 0, 0); break;
            default: break;
        }
    }
    if (kills) audio_kills(kills, A.hud[SWARM_HUD_PERCENT], kx/(float)kills);
}

static void bench_fill(float *o, int n, float t) {   // a synthetic swarm: 88 % solids in a swirling pack, the rest sparks and rings
    for (int i = 0; i < n; i++) {
        float *p = o + i*10, q = (float)i*2.399963f, u = sqrtf((float)i/(float)n), r = u*fminf(74, 6 + .62f*sqrtf((float)n)), a = q + t*(.25f + .2f*(1 - u)), m = (float)(i%100);
        float v[10] = { r*cosf(a), r*sinf(a), 0, a + 1.9f, .6f, m < 76 ? 1 : m < 86 ? 2 : m < 88 ? 3 : 4, 1, .12f, .6f, .5f };
        if (m >= 86 && m < 88) v[4] = 1.3f; if (m >= 76 && m < 86) { v[6] = .7f; v[7] = .25f; v[8] = 1; }
        if (m >= 88) { v[2] = 1; v[4] = .2f; v[6] = 1; v[7] = .6f; v[8] = .2f; v[9] = 1; }
        memcpy(p, v, 40);
    }
    float me[10] = { 0,0,0,t,.85f,0,.45f,.95f,1,.5f }; memcpy(o, me, 40);
}

#ifndef __EMSCRIPTEN__
static void write_wav_header(void) {
    unsigned d = (unsigned)A.pcm_n*4, r = 44100, b = r*4, z = 36 + d, s = 16; unsigned short pcm = 1, ch = 2, al = 4, bit = 16;
    fseek(A.wavf, 0, SEEK_SET); fwrite("RIFF", 1, 4, A.wavf); fwrite(&z, 4, 1, A.wavf); fwrite("WAVEfmt ", 1, 8, A.wavf); fwrite(&s, 4, 1, A.wavf);
    fwrite(&pcm, 2, 1, A.wavf); fwrite(&ch, 2, 1, A.wavf); fwrite(&r, 4, 1, A.wavf); fwrite(&b, 4, 1, A.wavf); fwrite(&al, 2, 1, A.wavf); fwrite(&bit, 2, 1, A.wavf); fwrite("data", 1, 4, A.wavf); fwrite(&d, 4, 1, A.wavf);
}
static void save_png(const char *path,int w,int h) {swarm_png(presentation,path);}
void write_png(unsigned char *pixels, const char *path,int w,int h) { Image im = { pixels, w, h, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 }; ExportImage(im, path);  }
#endif

// ---- the stage intro. The game has taken the first step of the stage and is held there; only the picture moves.
static bool is_foe(const float *p) { int k = (int)p[5]; return k == SWARM_KIND_CHASER || k == SWARM_KIND_DARTER || k == SWARM_KIND_BRUTE || k == SWARM_KIND_SHIELDED; }
static int cmp_rank(const void *a, const void *b) { float x = A.rank[*(const int *)a], y = A.rank[*(const int *)b]; return x < y ? -1 : x > y; }
static void intro_begin(void) {
    enum { BINS = 72 }; static int order[MAX_INST]; int bin[BINS] = {0}, m = 0, best = -1, from = 0;
    A.times = is_zen() ? &INTRO_ZEN : &INTRO_STAGE; A.intro = A.times->all; A.wide = 1; A.start_t = 0; A.tick = 0; A.foes = 0;
    // The swarm lights up in one sweep round the arena, from the far side of its widest gap, so a ring shows its opening.
    #define TURN(p) (atan2f((p)[1], (p)[0])/(2*PI) + .5f)
    for (int i = 0; i < A.inst_n; i++) if (is_foe(A.inst + i*10)) { order[m++] = i; bin[(int)(TURN(A.inst + i*10)*BINS)%BINS]++; }
    for (int i = 0; i < BINS; i++) { int k = 0; while (k < BINS && bin[(i + k)%BINS]*BINS*8 < m) k++; if (k > best) { best = k; from = (i + k)%BINS; } }
    for (int i = 0; i < m; i++) { float a = TURN(A.inst + order[i]*10) - (float)from/BINS; A.rank[order[i]] = a - floorf(a); }
    qsort(order, (size_t)m, sizeof *order, cmp_rank);
    for (int i = 0; i < m; i++) A.rank[order[i]] = (float)i/(float)m;
    // Fresh enemies grow in over the game's first 20 steps; after an intro that has shown them, they are there.
    for (int i = 0; i < A.inst_n; i++) A.growing[i] = is_foe(A.inst + i*10) && A.inst[i*10 + 4] < .3f;
    audio_play(SND_TITLE, is_zen() ? .40f : .85f, 1, 0, 0); fx.punch = fmaxf(fx.punch, .3f);
}
static void intro_end(void) { A.intro = 0; A.phase_t = 0; audio_play(SND_DROP, is_zen() ? .45f : .8f, 1, 0, 0); fx.punch = fmaxf(fx.punch, .5f); }
static void intro_show(void) {
    float steps = roundf(A.hud[SWARM_HUD_TIME]*60), grow = steps >= 1 && steps < 20 ? 20/steps : 1, t = A.times->all - A.intro;
    float run = clampf((t - A.times->count)/(A.times->counted - A.times->count), 0, 1), at = A.intro > 0 ? run*run*(3 - 2*run) : 1; int seen = 0, all = 0;
    for (int i = 0; i < A.inst_n; i++) {
        float *p = A.inst + i*10; if (!is_foe(p)) continue;
        if (A.growing[i]) { p[2] *= grow; p[4] *= grow; }
        all++; if (A.intro <= 0) continue;
        if (at < 1 && A.rank[i] >= at) { p[4] = 0; p[9] = 0; continue; }
        seen++; float age = (at - A.rank[i]) + fmaxf(0, t - A.times->counted)*2, k = expf(-age*9); p[4] *= 1 + .9f*k; p[9] += 1.5f*k + .45f*clampf(A.intro/.5f, 0, 1);
    }
    if (A.intro > 0) A.foes = all && seen < all ? (int)((double)A.hud[SWARM_HUD_ENEMIES]*seen/all) : (int)A.hud[SWARM_HUD_ENEMIES];
}

// Advances the game and everything shown by dt seconds.
static void update(float dt, float px, float py) {
    const float *h = A.hud; bool was_audio = A.audio_ok;
    if (A.offline && A.auto_play && !is_zen()) {      // the bot goes on by itself after each result, for clips
        int p = (int)h[SWARM_HUD_PHASE]; bool res = p == SWARM_PHASE_CLEARED || p == SWARM_PHASE_FAILED;
        if ((p == SWARM_PHASE_TITLE && !A.title) || (res && A.phase_t > 3)) A.start_t = .05f;
    }
    Input in = read_input(px, py, dt);
    if (in.any && !A.offline && !was_audio) { A.audio_ok = true; audio_open(); }
    A.start_t = fmaxf(0, A.start_t - dt);
    if (A.paused) return;
    A.time += dt;
    float slow = A.hud[SWARM_HUD_TIME_SCALE], gdt = 0; int n = 0; float *ev = A.ev;
    if (A.intro > 0) { A.intro -= dt; if (A.intro <= 0 || (in.press && A.times->all - A.intro > .2f)) intro_end(); }   // .2: a double click is one click
    A.wide = A.intro > 0 ? 1 : A.wide*expf(-dt*11);                  // skipped: a quick way in rather than a jump
    if (A.intro > 0) {
        gdt = dt; A.inst_n = (int)(swarm_instances(A.game, A.inst, MAX_INST*SWARM_INSTANCE_FLOATS)/SWARM_INSTANCE_FLOATS);
    } else if (A.hold > 0) {
        A.hold -= dt; A.drain = 1;
        if (A.hold <= 0) { ev = A.held; n = A.held_n; A.held_n = 0; }
    } else {
        gdt = dt*clampf(slow, .05f, 1);
        const bool starts = (in.btn & SWARM_BTN_START) || A.phase < 0 || A.fresh; A.fresh = false;   // exactly one step: a slow frame must not eat into the new stage, and the intro needs enemies that have begun to grow
        double t0 = now_ms(); swarm_frame(A.game, starts ? 1/60.0f : dt, in.mx, in.my, in.ax, in.ay, in.btn); A.game_ms += (now_ms() - t0 - A.game_ms)*.05;
        A.inst_n = (int)(swarm_instances(A.game, A.inst, MAX_INST*SWARM_INSTANCE_FLOATS)/SWARM_INSTANCE_FLOATS);
        swarm_hud(A.game, A.hud, SWARM_HUD_FLOATS); zen_count();
        for (int i = 0; i < A.inst_n; i++) if (A.inst[i*10 + 5] == SWARM_KIND_PLAYER) { A.ship_x = A.inst[i*10]; A.ship_y = A.inst[i*10 + 1]; break; }
        n = (int)(swarm_events(A.game, A.ev, MAX_EV*SWARM_EVENT_FLOATS)/SWARM_EVENT_FLOATS);
        for (int i = 0; i < n; i++) if ((int)A.ev[i*4] == SWARM_EV_DETONATE && A.hud[SWARM_HUD_PHASE] != SWARM_PHASE_HERD) {
            memcpy(A.held, A.ev, (size_t)n*16); A.held_n = n; n = 0; A.hold = HOLD; A.drain = 1; audio_hush(HOLD + .01f); break;
        }
        // the game sends WAVE for a stage that is new, and not for a retry
        if (!A.no_intro && !A.bench) for (int i = 0; i < n; i++) if ((int)A.ev[i*4] == SWARM_EV_WAVE) { intro_begin(); break; }
        if (A.hud[SWARM_HUD_PHASE] != SWARM_PHASE_HERD) memset(A.growing, 0, sizeof A.growing);
    }
    if (A.hud[SWARM_HUD_PHASE] == SWARM_PHASE_HERD) intro_show();
    if (A.intro > 0 && A.foes > 0 && A.foes < (int)A.hud[SWARM_HUD_ENEMIES] && A.time >= A.tick) { float k = (float)A.foes/A.hud[SWARM_HUD_ENEMIES]; audio_play(SND_TICK, .30f + .25f*k, 1 + .8f*k, .5f*k - .25f, 0); A.tick = A.time + .042f; }
    if (A.bench) { A.inst_n = A.bench; bench_fill(A.inst, A.bench, A.time); }
    swarm_world(presentation, (int)h[SWARM_HUD_PALETTE], dt, (float *)&world, sizeof world/sizeof(float));
    float arena = h[SWARM_HUD_ARENA_R] > 1 ? h[SWARM_HUD_ARENA_R] : 80;
    if (n) hear(ev, n, h[SWARM_HUD_CAM_X]);
    if (A.hold <= 0) A.drain *= expf(-dt*7);
    A.draw_n = swarm_effects(presentation, ev, n*4, A.inst, A.inst_n*SWARM_INSTANCE_FLOATS, arena, (uint32_t)h[SWARM_HUD_STYLE], fx_detail, gdt, dt, A.draw, (MAX_INST + 8000)*INST);

    int phase = (int)h[SWARM_HUD_PHASE]; A.phase_t += dt;
    if (phase != A.phase) {
        A.phase_t = 0; A.phase = phase; A.new_best = false;
        if (phase == SWARM_PHASE_HERD) swarm_trails(presentation);
        if (is_zen()) { if (phase == SWARM_PHASE_CLEARED) { A.new_best = h[SWARM_HUD_CHAIN] > A.zen_before; save(); } }
        else if ((phase == SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FINISHED) && !A.auto_play) {
            int st = (int)h[SWARM_HUD_WAVE]; float pc = h[SWARM_HUD_PERCENT];
            if (st > A.best_stage || (st == A.best_stage && pc > A.best_pct)) { A.new_best = true; A.best_stage = st; A.best_pct = pc; }
            if (h[SWARM_HUD_AVERAGE] > A.best_average) { A.new_best = true; A.best_average = h[SWARM_HUD_AVERAGE]; }
            save();
        }
    }
    // Soft flashes only, never more than three rises a second.
    float want = h[SWARM_HUD_FLASH]*.8f + fx.burst*.35f; A.flash_gap = fmaxf(0, A.flash_gap - dt);
    if (want > A.flash + .05f && A.flash_gap <= 0) { A.flash = want; A.flash_gap = .34f; } else A.flash = fminf(A.flash*expf(-dt*7), fmaxf(want, A.flash*expf(-dt*7)));
    float tension = clampf(fmaxf(h[SWARM_HUD_DANGER]*.8f, 1 - h[SWARM_HUD_TIME_LEFT]/40), 0, 1);
    audio_state(phase == SWARM_PHASE_TITLE ? 0 : A.intro > 0 ? 2 : phase == SWARM_PHASE_HERD ? 1 : phase == SWARM_PHASE_CHAIN ? 2 : 3, phase == SWARM_PHASE_HERD ? tension : 0, h[SWARM_HUD_CHARGE], clampf(1 - slow, 0, 1));
}

#ifdef __EMSCRIPTEN__
EM_JS(void, web_picture, (const unsigned char *px, int w, int h), { if (window.swarmPicture) window.swarmPicture(HEAPU8.slice(px, px + w*h*4), w, h); });
#endif
static void picture(const View *v, float dt) {
    swarm_picture(presentation, A.hud, SWARM_HUD_FLOATS, A.zen_total, A.draw, A.draw_n*INST, v, dt);
}
void picture_ready(const unsigned char *px, int keeps) {
#ifdef __EMSCRIPTEN__
    web_picture(px, PICTURE_W, PICTURE_H);
#else
    if (A.result && A.time >= (A.at_n ? A.at[0] : 0)) {
        ExportImage((Image){ (void *)px, PICTURE_W, PICTURE_H, 1, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 }, A.result);
        printf("%s  t=%.2f phase %d stage %d percent %.1f chain %.0f palette %d kept %d times\n", A.result, A.time, (int)A.hud[0], (int)A.hud[9], A.hud[21], A.hud[3], (int)A.hud[27], keeps); A.result = NULL;
    }
#endif

}
static void draw(int w, int h, float dt, bool to_image) {
    const float *hd = A.hud; int phase = (int)hd[SWARM_HUD_PHASE]; bool res = phase == SWARM_PHASE_FAILED || phase == SWARM_PHASE_CLEARED || phase == SWARM_PHASE_FINISHED;
    View v = {0}; float zoom = hd[SWARM_HUD_CAM_ZOOM]; const float jolt = A.off & OFF_SHAKE ? 0 : 1; if (A.bench) zoom = .42f;
    static float dim = 1; float to = phase == SWARM_PHASE_TITLE ? .62f : A.paused ? .35f : res ? .50f : 1; dim += (to - dim)*(1 - expf(-dt*4));
    v.cam_x = A.bench ? 0 : hd[SWARM_HUD_CAM_X]; v.cam_y = A.bench ? 0 : hd[SWARM_HUD_CAM_Y]; v.zoom = zoom*(1 + jolt*(.085f*fx.punch - (A.hold > 0 ? .02f : 0))); v.arena = hd[SWARM_HUD_ARENA_R] > 1 ? hd[SWARM_HUD_ARENA_R] : 80;
    // the intro looks at the whole arena, drifting in, then goes to where the game wants the camera
    if (A.wide > .001f) {
        float t = A.times->all - A.intro, k = clampf((t - A.times->push)/(A.times->all - A.times->push), 0, 1), in = A.intro > 0 ? 1 - k*k*k*(k*(6*k - 15) + 10) : A.wide_from*A.wide; if (A.intro > 0) A.wide_from = in;
        float a = (float)w/(float)h; bool upright = (float)h > (float)w*1.1f; float hu = (float)h/fminf((float)h/100, (float)w/82), size = upright ? fmaxf(fmaxf(2.15f, 2.22f/a), 2.03f*hu/(hu - INTRO_TOP - INTRO_BELOW - 23)) : fmaxf(2.28f, 3.8f/a), all = v.arena*size, far = fmaxf(44, 36/a)/all*(1 + .03f*fminf(t, A.times->all));
        v.zoom *= powf(far/zoom, in); v.cam_x = v.cam_x*(1 - in) - (upright ? 0 : .175f*all*a)*in; v.cam_y = v.cam_y*(1 - in) - .05f*v.arena*in;   // wide: the words have the left side
        // a short screen, as under the bars of a phone's browser: up, clear of the words below
        if (upright) v.cam_y -= fmaxf(0, .515f + 1.015f/size - (fminf(hu*.5f + 42, hu - INTRO_BELOW) - 2)/hu)*all*in;
    }
    // the number owns the top of the picture during the chain, so the action moves down
    static float lift; lift += ((phase == SWARM_PHASE_CHAIN ? 1 : res ? .5f : 0) - lift)*(1 - expf(-dt*3)); v.cam_y += lift*44/v.zoom*.085f;
    if (A.look[0] > 0) { v.zoom *= A.look[0]; v.cam_x += A.look[1]*44/v.zoom; v.cam_y += A.look[2]*44/v.zoom; v.pitch = A.look[3]; }
    v.shake = A.hold > 0 ? 0 : jolt*clampf(hd[SWARM_HUD_SHAKE] + .5f*fx.punch, 0, 1); v.time = A.time; v.dt = A.hold > 0 || A.paused ? 0 : dt*clampf(hd[SWARM_HUD_TIME_SCALE], .05f, 1);
    v.flash = A.flash; v.ca = .004f*A.flash + .006f*fx.punch + .02f*fx.hurt; v.dim = dim; v.hurt = fx.hurt*.22f; v.drain = A.drain*.92f; v.danger = phase == SWARM_PHASE_HERD ? hd[SWARM_HUD_DANGER]*(is_zen() ? .5f : 1) : 0;
    for (int i = 0; i < A.inst_n; i++) if (A.inst[i*10 + 5] == 0) { v.player_x = A.inst[i*10]; v.player_y = A.inst[i*10 + 1]; v.player_on = true; break; }
    if (!A.bench) picture(&v, dt);
    
    A.view_w = w; A.view_h = h;
    HudIn hi = { .w = w, .h = h, .time = A.time, .dt = A.paused ? 0 : dt, .hud = hd, .pick = A.pick, .off = A.off, .kept = A.kept, .card = A.card, .device = A.device, .in_intro = A.intro > 0, .times = A.times, .intro = A.times->all - A.intro, .intro_foes = A.foes, .muted = A.muted, .paused = A.paused, .best_stage = A.best_stage, .best_pct = A.best_pct, .best_average = A.best_average, .new_best = A.new_best,
        .choice = A.choice, .zen_total = A.zen_total, .zen_best = A.zen_best, .safe_left = A.web[21], .safe_top = A.web[22] };
    memcpy(hi.stick, A.web + 9, 16); hi.stick_on = A.web[13] > 0;
    char fps[96] = ""; if (A.fps_on) { int k = snprintf(fps, sizeof fps, "%.0f FPS  WORST %.0f MS  QUALITY %d", A.fps, A.fps_worst, A.quality); if (A.blast_ms > 0) snprintf(fps + k, sizeof fps - (size_t)k, "  BLAST %.0f FPS, WORST %.0f MS", A.blast_fps, A.blast_worst); }
    hi.fps = fps; A.seg_n = A.bench ? 0 : swarm_draw_hud(presentation, A.segs, &hi, hd, SWARM_HUD_FLOATS);
    if (!A.bench && swarm_target_passed(presentation)) { audio_play(SND_TARGET, .75f, 1, 0, 0); fx.punch = fmaxf(fx.punch, .45f); }
    swarm_screen(presentation,&v,w,h,A.quality,A.draw,A.draw_n*INST,to_image,A.perf);
}

// When frames miss the screen's own rate, drop a level of effects within a fraction of a second. A chain costs more than the rest, so it has
// a level of its own, remembered for the next one; the change then hides in the flash. Up to 120 Hz is worth anti-aliasing and reflections
// (levels 1 and 2), but a smaller picture only 60. If two drops bring nothing, the limit is not the drawing: go back and stop trying.
#define SHARP 2
static void adapt(double ms) {
    static double sum, before, budget = 1000/60.0, low = 1e9; static int n, settle = 60, useless, level[2], was; static bool stop;
    const bool chain = (int)A.hud[SWARM_HUD_PHASE] == SWARM_PHASE_CHAIN;
    static double worst, slow; static int frames, over; A.fps_t += ms;       // what the counter shows, twice a second
    worst = fmax(worst, ms); frames++; if (A.fps_t >= 500) { A.fps = 1000*frames/A.fps_t; A.fps_worst = worst; A.fps_t = worst = frames = 0; }
    if (chain) { if (!over) slow = A.blast_ms = 0; over++; A.blast_ms += ms; slow = fmax(slow, ms); A.blast_fps = 1000*over/A.blast_ms; A.blast_worst = slow; } else over = 0;
    if (A.fixed_quality || ms > 250) return;
    if (chain != was) { was = chain; level[1] = level[1] > level[0] ? level[1] : level[0]; sum = before = n = 0; settle = settle > 3 ? settle : 3; }
    A.quality = level[chain]; fx_detail = 1 - .15f*(float)A.quality;
    if (settle > 0) { settle--; return; }
    sum += fmin(ms, 60); if (++n < 20) return;
    const double avg = sum/n; sum = n = 0;
    if (avg < low) { low = avg; budget = fmin(fmax(low, 1000/120.0), 1000/60.0); }    // the fastest it has been is the screen's rate
    if (stop) return;
    if (before > 0) { if (avg > before*.94) useless++; else useless = 0; }
    before = 0;
    if (useless >= 2) { level[chain] = level[chain] > 2 ? level[chain] - 2 : 0; stop = true; }
    else if (avg > (level[chain] < SHARP ? budget : 1000/60.0)*1.12 && level[chain] < QUALITIES - 1) { before = avg; level[chain]++; settle = 6; }
}

static void args(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i], *v = i + 1 < argc ? argv[i + 1] : "";
        #define ARG(s) (!strcmp(a, s))
        if (ARG("--shot")) { A.shot = v; i++; A.offline = true; } else if (ARG("--frames")) { A.frames_dir = v; i++; A.offline = true; } else if (ARG("--result")) { A.result = v; i++; A.offline = true; } else if (ARG("--wav")) { A.wav = v; i++; A.offline = true; }
        else if (ARG("--at")) { i++; for (const char *p = v; *p && A.at_n < 32;) { A.at[A.at_n++] = strtof(p, (char **)&p); if (*p == ',') p++; else break; } }
        else if (ARG("--seed")) { A.seed = strtoull(v, NULL, 10); A.seeded = true; i++; } else if (ARG("--auto")) A.auto_play = true; else if (ARG("--stage")) { A.stage = atoi(v); i++; } else if (ARG("--zen")) { A.zen = atoi(v); if (A.zen < 1) A.zen = 1; i++; } else if (ARG("--title")) A.title = true;
        else if (ARG("--size")) { if (sscanf(v, "%dx%d", &A.w, &A.h) == 2) A.sized = true; i++; } else if (ARG("--quality")) { A.quality = atoi(v); A.fixed_quality = true; i++; }
        else if (ARG("--bench")) { A.bench = atoi(v); if (A.bench > MAX_INST) A.bench = MAX_INST; i++; } else if (ARG("--touch")) A.device = DEVICE_TOUCH; else if (ARG("--pad")) A.device = DEVICE_PAD; else if (ARG("--no-intro")) A.no_intro = true; else if (ARG("--card")) A.card = true; else if (ARG("--look")) { sscanf(v, "%f,%f,%f,%f", &A.look[0], &A.look[1], &A.look[2], &A.look[3]); i++; } else if (ARG("--fps")) A.fps_on = true; else if (ARG("--perf")) A.perf = A.offline = true;
        else { printf("swarm [--seed N] [--size WxH] [--quality 0..%d] [--stage N | --zen ROUND] [--auto] [--title] [--touch|--pad] [--no-intro] [--card] [--look ZOOM,X,Y,PITCH] [--fps] [--perf]\n      [--shot FILE --at S[,S...]] [--frames DIR --at SECONDS] [--wav FILE] [--bench N]\n      [--result FILE [--at SECONDS]]   the picture SHARE RESULT makes, of the first result (after SECONDS)\n", QUALITIES - 1); if (ARG("--help")) exit(0); }
    }
}

#ifndef __EMSCRIPTEN__
static int cmpd(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return x < y ? -1 : x > y; }
static void run_bench(void) {
    enum { M = 300 }; static double cpu[M], gpu[M], sim[M]; GLuint q; glGenQueries(1, &q);
    for (int i = -60; i < M; i++) {
        double t0 = now_ms(); update(1/60.0f, 1, 1); double t1 = now_ms();
        glBeginQuery(GL_TIME_ELAPSED, q); draw(A.w, A.h, 1/60.0f, true); glEndQuery(GL_TIME_ELAPSED); double t2 = now_ms();
        GLuint64 ns = 0; glGetQueryObjectui64v(q, GL_QUERY_RESULT, &ns);
        if (i >= 0) { sim[i] = t1 - t0; cpu[i] = t2 - t1; gpu[i] = (double)ns/1e6; }
    }
    qsort(sim, M, 8, cmpd); qsort(cpu, M, 8, cmpd); qsort(gpu, M, 8, cmpd);
    printf("bench %d instances (%d drawn), quality %d: update %.2f ms, draw calls %.2f ms (p95 %.2f), GPU %.2f ms (p95 %.2f) on %s\n", A.bench, A.draw_n, A.quality, sim[M/2], cpu[M/2], cpu[M*95/100], gpu[M/2], gpu[M*95/100], description);
}
// Every frame's cost by pass while a chain runs (or everywhere, when none does), then the mean of the slowest twentieth.
static void perf(int frame, double cpu) {
    static const char *const NAME[] = { PASS_NAMES }; static double all[60*120], top[PASSES + 2]; static double (*rows)[PASSES + 2]; static int n;
    if (frame == 0) {
        qsort(all, (size_t)n, 8, cmpd); double cut = all[n*95/100]; int m = 0;
        for (int i = 0; i < n; i++) if (rows[i][PASSES] >= cut) { m++; for (int k = 0; k < PASSES + 2; k++) top[k] += rows[i][k]; }
        printf("GPU: median %.2f ms, 95%% %.2f, most %.2f. The slowest 5%%:", all[n/2], cut, all[n - 1]);
        for (int k = 0; k < PASSES; k++) printf("  %s %.2f", NAME[k], top[k]/m);
        printf("  | CPU %.2f\n", top[PASSES + 1]/m); return;
    }
    if (!rows) rows = calloc(60*120, sizeof *rows);
    if (n >= 60*120) return;
    static bool chain; if ((int)A.hud[SWARM_HUD_PHASE] == SWARM_PHASE_CHAIN) { if (!chain) n = 0; chain = true; } else if (chain) return;
    swarm_time(presentation,render_ms,10); double sum = 0; for (int k = 0; k < PASSES; k++) { rows[n][k] = render_ms[k]; sum += render_ms[k]; }
    rows[n][PASSES] = all[n] = sum; rows[n++][PASSES + 1] = cpu;
}
static void run_offline(void) {
    if (A.result) {                                                  // as fast as it goes: only the blast and what follows is drawn
        for (int i = 0; A.result && i < 3600*30; i++) { update(1/60.0f, 1, 1); if (A.hud[SWARM_HUD_PHASE] > SWARM_PHASE_HERD || i%60 == 0) draw(A.w, A.h, 1/60.0f, true); }
        return;
    }
    float end = A.at_n ? A.at[A.at_n - 1] : 10; int total = (int)lroundf(end*60);
    if (A.frames_dir) mkdir(A.frames_dir, 0755);
    if (A.wav) { A.wavf = fopen(A.wav, "wb"); if (A.wavf) write_wav_header(); }
    for (int i = 1; i <= total; i++) {
        double t0 = now_ms();  update(1/60.0f, 1, 1); draw(A.w, A.h, 1/60.0f, true);
        if (A.perf) perf(i, now_ms() - t0);
        if (A.wavf) { short pcm[735*2]; audio_render(A.wavbuf, 735); for (int k = 0; k < 1470; k++) { A.peak = fmaxf(A.peak, fabsf(A.wavbuf[k])); pcm[k] = (short)(A.wavbuf[k]*32767); } fwrite(pcm, 4, 735, A.wavf); A.pcm_n += 735; }
        if (A.frames_dir) { char p[1024]; snprintf(p, sizeof p, "%s/%05d.png", A.frames_dir, i); save_png(p, A.w, A.h); }
        while (A.shot && A.at_i < A.at_n && i >= (int)lroundf(A.at[A.at_i]*60)) {
            char p[1024]; const char *dot = strrchr(A.shot, '.');
            if (A.at_n == 1 || !dot) snprintf(p, sizeof p, "%s", A.shot); else snprintf(p, sizeof p, "%.*s-%05.2f%s", (int)(dot - A.shot), A.shot, A.at[A.at_i], dot);
            save_png(p, A.w, A.h); printf("%s  t=%.2f phase %d stage %d enemies %.0f percent %.1f palette %d style %d drawn %d hash %016llx\n", p, A.at[A.at_i], (int)A.hud[0], (int)A.hud[9], A.hud[10], A.hud[21], (int)A.hud[27], (int)A.hud[28], A.draw_n, (unsigned long long)swarm_hash(A.game)); A.at_i++;
        }
    }
    if (A.wavf) { write_wav_header(); fclose(A.wavf); printf("%s: %.1f s, peak %.3f\n", A.wav, (double)A.pcm_n/44100, A.peak); }
    if (A.perf) perf(0, 0);
    printf("game %.2f ms a frame (recent average); %s\n", A.game_ms, description);
}
static void loop(void) {
    double last = now_ms();
    while (!WindowShouldClose()) {
        double t = now_ms(), ms = t - last; last = t; int w = GetRenderWidth(), h = GetRenderHeight();
        if (IsKeyPressed(KEY_F11)) ToggleBorderlessWindowed();
        update(fminf((float)ms/1000, .1f), (float)w/(float)GetScreenWidth(), (float)h/(float)GetScreenHeight());
        if (w > 0 && h > 0) draw(w, h, fminf((float)ms/1000, .1f), false);
        SwapScreenBuffer(); PollInputEvents(); adapt(ms);
    }
}
#else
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
static void web_frame(void) {
    static double last, start, done; static bool frozen; static int shown = -1; double t = emscripten_get_now(); int w, h;
    if (last == 0) { last = start = t; EM_ASM({ if (window.swarmReady) window.swarmReady(); }); }
    double ms = t - last; last = t; web_size(&w, &h, A.sized ? A.w : 0, A.sized ? A.h : 0);
    if (frozen) return;                                              // a test asked for one exact moment
    bool stepped = A.at_n > 0; int steps = stepped ? 4 : 1;
    for (int i = 0; i < steps && !frozen; i++) {
        float dt = stepped || A.bench ? 1/60.0f : fminf((float)ms/1000, .1f); A.offline = stepped;
        update(dt, 1, 1); draw(w, h, dt, false); if (stepped && A.time >= A.at[0] - .001f) frozen = true;
    }
    if (A.bench) { unsigned char px[4]; glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px); }   // waits for the GPU
    double cpu = emscripten_get_now() - t; A.cpu_ms += (cpu - A.cpu_ms)*.05; A.frame_ms += (ms - A.frame_ms)*.05; A.frames++; done = t - start; (void)done;
    int phase = (int)A.hud[SWARM_HUD_PHASE];
    HudBox b; swarm_pause_button(w, h, A.web[21], A.web[22], &b); bool way = swarm_corner_shown(phase, is_zen(), A.intro > 0, A.paused); A.web[17] = b.x + b.w*.5f; A.web[18] = b.y + b.h*.5f; A.web[19] = way ? b.w*.66f : 0;   // a finger needs more room than an arrow
    if (phase != shown) { shown = phase; web_phase(phase, (int)A.hud[SWARM_HUD_WAVE], A.hud[SWARM_HUD_PERCENT], is_zen(), A.hud[SWARM_HUD_AVERAGE], A.zen_total, A.zen_best); }
    if (A.frames%5 == 0 || frozen) { double more[14] = { is_zen(), A.hud[SWARM_HUD_ZEN_KILLS], A.zen_total, A.zen_best, A.hud[SWARM_HUD_PALETTE], A.hud[SWARM_HUD_STYLE], A.hud[SWARM_HUD_AVERAGE], A.hud[SWARM_HUD_NEXT_IN], A.choice, A.hud[SWARM_HUD_SWARM], A.hud[SWARM_HUD_HEALTH], A.paused, A.pick, A.off }; char hs[20]; snprintf(hs, sizeof hs, "%016llx", (unsigned long long)swarm_hash(A.game)); web_stats(1000/fmax(A.frame_ms, .01), A.frame_ms, A.cpu_ms, A.game_ms, A.draw_n, hs, description, A.time, phase, (int)A.hud[SWARM_HUD_WAVE], A.hud[SWARM_HUD_PERCENT], frozen, A.quality, A.ship_x, A.ship_y, A.intro, A.hud[SWARM_HUD_TIME_LEFT], A.hud[SWARM_HUD_CHARGE], A.hud[SWARM_HUD_DASH], A.device, more); }
    if (!stepped) { adapt(ms); PollInputEvents(); }
}
#endif

// The eight stages are the same for everybody, always, so that scores can be compared. Zen is the mode that changes.
#define CHALLENGE 142           // the bot clears all eight on it

static int argc = 1;
static char *argv[128] = { "swarm" };
#ifdef __EMSCRIPTEN__
EMSCRIPTEN_KEEPALIVE
#endif
void game_arg(const char *arg) { if (argc < 127) argv[argc++] = strdup(arg); }
int game_run(void) {
#ifdef __EMSCRIPTEN__
    EM_ASM({ for (const arg of window.gameArgs || []) _game_arg(stringToUTF8OnStack(arg)); });
#endif
    A.seed = CHALLENGE;
    A.w = 1280; A.h = 720; A.phase = -1; args(argc, argv);
#ifndef __EMSCRIPTEN__
    if (A.bench) A.offline = true;
    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(A.offline ? FLAG_WINDOW_HIDDEN : FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);
#else
    SetTraceLogLevel(LOG_WARNING);
#endif
    InitWindow(A.offline ? 64 : A.w, A.offline ? 64 : A.h, "Kovageddon"); SetExitKey(KEY_NULL);
    if (!IsWindowReady()) { fprintf(stderr, "swarm: no usable OpenGL 3.3 / WebGL2 context\n"); return 1; }
    audio_init(); A.times = &INTRO_STAGE;
#ifdef __EMSCRIPTEN__
    if (EM_ASM_INT({ return matchMedia('(prefers-reduced-motion: reduce)').matches; })) A.off = OFF_SHAKE;   // until the player says otherwise
#endif
    save(); sound_set();   // nothing to add yet: this loads
    presentation = swarm_presentation((uint32_t)A.seed + 1);
    A.game = swarm_new(A.seed); if (!A.game) return 1;
    if (A.stage) swarm_start_stage(A.game, (uint32_t)A.stage); else if (A.zen) zen_begin(A.seeded || A.offline || A.at_n ? A.seed : any_seed(), A.zen);
    swarm_hud(A.game, A.hud, SWARM_HUD_FLOATS);
#ifdef __EMSCRIPTEN__
    web_setup(A.web); emscripten_set_main_loop(web_frame, 0, 1);
#else
    if (A.bench) run_bench(); else if (A.offline) run_offline(); else loop();
    swarm_close(presentation); swarm_free(A.game); CloseWindow();
#endif
    return 0;
}
