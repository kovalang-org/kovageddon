#ifndef SWARM_HUD_H
#define SWARM_HUD_H
#include "render.h"
#define HUD_MAX_SEGS 6000
// The stage intro, in seconds: the count runs, the camera pushes in, play begins.
#define INTRO 3.40f
#define INTRO_COUNT .30f
#define INTRO_COUNTED 1.25f
#define INTRO_PUSH 2.60f
// Upright, in hundredths of the height or 82nds of the width: where the words start, and the room the ones below the arena need.
#define INTRO_TOP 4
#define INTRO_BELOW 35
enum { DEVICE_COMPUTER, DEVICE_TOUCH, DEVICE_PAD };   // what the player used last
typedef struct {
    int w, h; float time, dt;
    const float *hud;           // SWARM_HUD_*
    int daily; bool is_daily; int seed;
    int device; bool muted, paused;
    float intro; int intro_foes; bool in_intro;   // seconds into the stage intro, and how many enemies it has shown
    float stick[4]; bool stick_on;      // origin and thumb, pixels
    int best_stage; float best_pct; bool new_best;
} HudIn;
int hud_build(HudSeg *out, const HudIn *in);
float hud_percent_shown(void);
bool hud_target_passed(void);           // true for the one frame in which the count passes the target
#endif
