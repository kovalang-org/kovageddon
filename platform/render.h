#ifndef SWARM_RENDER_H
#define SWARM_RENDER_H
#include <stdbool.h>
#include <stdint.h>
#include "fx.h"

typedef struct { float x0, y0, x1, y1, half, glow, shadow, pad, r, g, b, a; } HudSeg;

typedef struct {
    float cam_x, cam_y, zoom, arena;
    float pitch;          // degrees above the floor; 0 is the game's own 57
    float shake;          // 0..1
    float time, dt;       // presentation clock
    float flash, ca, dim, hurt, drain, danger;
    float player_x, player_y;
    bool player_on;
} View;

#define QUALITIES 6
enum { PASSES = 10 };
#define PASS_NAMES "maps", "swarm", "floor", "mirror", "rings+tails", "embers", "resolve", "fire+dust", "bloom", "final"
#endif
