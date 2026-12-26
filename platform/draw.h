// The strokes everything on the HUD layer is made of. Only for use inside hud_build().
#ifndef SWARM_DRAW_H
#define SWARM_DRAW_H
#include "render.h"
typedef struct { float r, g, b; } Col;
static const Col CYAN = {.35f,.92f,1}, WHITE = {.93f,.97f,1}, DIM = {.50f,.62f,.78f}, AMBER = {1,.68f,.22f}, MAG = {1,.18f,.62f}, BLACK = {0,0,0};
// Pixels, y down. half is half the thickness, glow and shadow reach out from the edge.
void seg(float x0, float y0, float x1, float y1, float half, float glow, float shadow, Col c, float a);
void arc(float cx, float cy, float r, float a0, float a1, float half, float glow, Col c, float a);
// size is the cap height; ax is 0 left, .5 centre, 1 right; weight is the stroke as a share of the height.
void text(const char *s, float x, float y, float size, float ax, float weight, float glow, Col c, float a);
float text_width(const char *s, float size);
// guide.c: a rounded outline and a rounded area; r is the corner's radius.
void box(float x, float y, float w, float h, float r, float half, Col c, float a);
void fill(float x, float y, float w, float h, float r, Col c, float a);
static inline float clamp01(float t) { return t < 0 ? 0 : t > 1 ? 1 : t; }
static inline float ease(float t) { t = clamp01(t); return 1 - (1 - t)*(1 - t)*(1 - t); }
static inline float smooth(float t) { t = clamp01(t); return t*t*(3 - 2*t); }
static inline Col mixc(Col a, Col b, float t) { return (Col){ a.r + (b.r - a.r)*t, a.g + (b.g - a.g)*t, a.b + (b.b - a.b)*t }; }

// guide.c: how to play, as a moving picture for the device in hand. Fills the box, centred on cx.
int swarm_guide(int device, float cx, float top, float w, float h, bool tall, float time, void *out, size_t room);
#endif
