#include "platform/hud.h"
#include "platform/picture.h"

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
#else
#define PAGE 0
#endif
#include <raylib.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "platform/audio.h"
#if defined(__APPLE__)
#define SAVE_OS 1
#elif defined(_WIN32)
#define SAVE_OS 2
#else
#define SAVE_OS 0
#endif
#ifndef GL_TIME_ELAPSED
#define GL_TIME_ELAPSED 0x88BF
#endif
typedef FILE *FILE_PTR;
void page_start(void);
void web_pack_read(unsigned char *to, int n);
int web_load(double *d);
int web_store(const double *d);
void web_cursor(int hand);
void web_picture(const unsigned char *px, int w, int h);
void web_setup(float *p);
void web_size(int *w, int *h, int fw, int fh);
void web_stats(double fps, double ms, double cpu, double game, int n, const char *hash, const char *desc, double time, int phase, int stage, double pct, int ready, int quality, double sx, double sy, double intro, double left, double charge, double dash, int device, const double *more);
void web_phase(int phase, int stage, double pct, int zen, double average, double total, double best);
int web_reduced(void);
void web_ready(void);
void web_pause(int on);
const char * web_args(void);
