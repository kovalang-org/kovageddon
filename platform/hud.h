#ifndef SWARM_HUD_H
#define SWARM_HUD_H
#include "render.h"
#define HUD_MAX_SEGS 6000
typedef struct {
    int w, h; float time, dt;
    const float *hud;           // SWARM_HUD_*
    int daily; bool is_daily; int seed;
    bool touch, touch_seen, web, muted, paused;
    float stick[4]; bool stick_on;      // origin and thumb, pixels
    int best_stage; float best_pct; bool new_best;
} HudIn;
int hud_build(HudSeg *out, const HudIn *in);
float hud_percent_shown(void);
bool hud_target_passed(void);           // true for the one frame in which the count passes the target
#endif
