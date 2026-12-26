void game_arg(const char *arg);
int game_run(void);
#include "platform/hud.h"
#include "platform/picture.h"

static inline FxOut effects_now(void) { return fx; }
static inline void effects_show(FxOut value) { fx = value; }
#include <math.h>
#include "platform/gl.h"
static inline const char *source_back(void) {
    static const char data[] = {
#embed "platform/shaders/back.glsl"
    , 0 };
    return data;
}
static inline const char *source_common(void) {
    static const char data[] = {
#embed "platform/shaders/common.glsl"
    , 0 };
    return data;
}
static inline const char *source_fire(void) {
    static const char data[] = {
#embed "platform/shaders/fire.glsl"
    , 0 };
    return data;
}
static inline const char *source_floor(void) {
    static const char data[] = {
#embed "platform/shaders/floor.glsl"
    , 0 };
    return data;
}
static inline const char *source_gloss(void) {
    static const char data[] = {
#embed "platform/shaders/gloss.glsl"
    , 0 };
    return data;
}
static inline const char *source_halo(void) {
    static const char data[] = {
#embed "platform/shaders/halo.glsl"
    , 0 };
    return data;
}
static inline const char *source_hud(void) {
    static const char data[] = {
#embed "platform/shaders/hud.glsl"
    , 0 };
    return data;
}
static inline const char *source_light(void) {
    static const char data[] = {
#embed "platform/shaders/light.glsl"
    , 0 };
    return data;
}
static inline const char *source_post(void) {
    static const char data[] = {
#embed "platform/shaders/post.glsl"
    , 0 };
    return data;
}
static inline const char *source_ring(void) {
    static const char data[] = {
#embed "platform/shaders/ring.glsl"
    , 0 };
    return data;
}
static inline const char *source_shape(void) {
    static const char data[] = {
#embed "platform/shaders/shape.glsl"
    , 0 };
    return data;
}
static inline const char *source_spark(void) {
    static const char data[] = {
#embed "platform/shaders/spark.glsl"
    , 0 };
    return data;
}
static inline const char *source_wave(void) {
    static const char data[] = {
#embed "platform/shaders/wave.glsl"
    , 0 };
    return data;
}
#include <stdio.h>
#ifdef __EMSCRIPTEN__
#define PAGE 1
void web_pack_read(unsigned char *to, int n);
#else
#define PAGE 0
static inline void web_pack_read(unsigned char *to, int n) {}
#endif
void describe_gpu(const char *text);
void write_png(unsigned char *pixels,const char *path,int w,int h);
