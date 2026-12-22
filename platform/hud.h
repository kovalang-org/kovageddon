#ifndef SWARM_HUD_H
#define SWARM_HUD_H
#include "render.h"
#define HUD_MAX_SEGS 6000
// The stage intro, in seconds: the count runs, the camera pushes in, play begins.
typedef struct { float all, count, counted, push; } IntroTimes;
static const IntroTimes INTRO_STAGE = { 3.40f, .30f, 1.25f, 2.60f }, INTRO_ZEN = { 1.35f, .06f, .62f, .85f };
// Upright, in hundredths of the height or 82nds of the width: where the words start, and the room the ones below the arena need.
#define INTRO_TOP 4
#define INTRO_BELOW 35
enum { DEVICE_COMPUTER, DEVICE_TOUCH, DEVICE_PAD };   // what the player used last
typedef struct {
    int w, h; float time, dt;
    const float *hud;           // SWARM_HUD_*
    int device; bool muted, paused;
    const IntroTimes *times; float intro; int intro_foes; bool in_intro;   // seconds into the stage intro, and how many enemies it has shown
    float stick[4]; bool stick_on;      // origin and thumb, pixels
    int best_stage; float best_pct, best_average; bool new_best;
    int choice, pick;                   // on the title: 0 stages, 1 Zen; on the pause screen: 0 resume, 1 quit, then the switches
    int off;                            // OFF_*, what the player has switched off
    bool kept;                          // a charge from before the pause waits for its press
    double zen_total, zen_best;         // over all visits. The best takes a blast in only when its chain has ended.
    const char *fps;                    // the frame counter, or empty
    bool card;                          // only the name, for the picture that links show
    float safe_left, safe_top;          // pixels lost to a notch
} HudIn;
enum { OFF_MUSIC = 1, OFF_SOUND = 2, OFF_SHAKE = 4 };
typedef struct { float x, y, w, h; } HudBox;
int hud_choices(int w, int h, bool paused, HudBox out[5]);                            // the title's two buttons, or the pause screen's two and its three switches. Returns how many.
int hud_choice_step(int w, int h, bool paused, int at, int dx, int dy);               // where a push from one leads; dy is down
HudBox hud_corner(int w, int h, float safe_left, float safe_top);                     // the pause button
bool hud_corner_shown(int phase, bool zen, bool in_intro, bool paused);
int hud_build(HudSeg *out, const HudIn *in);
int hud_picture(HudSeg *out, int w, int h, const float *hud, double zen_total);       // the words on the picture for sharing
float hud_percent_shown(void);
bool hud_target_passed(void);           // true for the one frame in which the count passes the target, or in Zen the best blast
#endif
