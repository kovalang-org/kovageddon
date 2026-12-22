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

bool render_init(void);
// Effects are dropped in this order when frames run long: MSAA, reflections and refraction, tails, resolution.
typedef struct { float scale; int samples; bool mirror, tails, refract; int light; } Quality;
#define QUALITIES 6
extern const Quality QUALITY[QUALITIES];     // 0 is the best
void render_resize(int w, int h, int quality);
void render_set_view(const View *v);
// Pixel (y down, output pixels) to the arena plane z = 0.
void render_unproject(float px, float py, float *x, float *y);
// inst holds rows of INST floats. Draws the frame into the output target: the window, or an offscreen image when capturing.
void render_frame(const float *inst, int count, const HudSeg *hud, int hud_count, bool to_image);
void render_reset_trails(void);
unsigned char *render_read_rgba(void);   // free with free(); rows top to bottom
const char *render_describe(void);
enum { PASSES = 10 };
#define PASS_NAMES "maps", "swarm", "floor", "mirror", "rings+tails", "embers", "resolve", "fire+dust", "bloom", "final"
extern double render_ms[PASSES]; extern bool render_timed; void render_timing(void);   // GPU time of the last frame, desktop only
#endif
