#include "src/hud.h"
#include "src/picture.h"

#include <math.h>
#include "src/gl.h"
static inline const char *source_back(void) {
    static const char data[] = {
#embed "src/shaders/back.glsl"
    , 0 };
    return data;
}
static inline const char *source_common(void) {
    static const char data[] = {
#embed "src/shaders/common.glsl"
    , 0 };
    return data;
}
static inline const char *source_fire(void) {
    static const char data[] = {
#embed "src/shaders/fire.glsl"
    , 0 };
    return data;
}
static inline const char *source_floor(void) {
    static const char data[] = {
#embed "src/shaders/floor.glsl"
    , 0 };
    return data;
}
static inline const char *source_gloss(void) {
    static const char data[] = {
#embed "src/shaders/gloss.glsl"
    , 0 };
    return data;
}
static inline const char *source_halo(void) {
    static const char data[] = {
#embed "src/shaders/halo.glsl"
    , 0 };
    return data;
}
static inline const char *source_hud(void) {
    static const char data[] = {
#embed "src/shaders/hud.glsl"
    , 0 };
    return data;
}
static inline const char *source_light(void) {
    static const char data[] = {
#embed "src/shaders/light.glsl"
    , 0 };
    return data;
}
static inline const char *source_post(void) {
    static const char data[] = {
#embed "src/shaders/post.glsl"
    , 0 };
    return data;
}
static inline const char *source_ring(void) {
    static const char data[] = {
#embed "src/shaders/ring.glsl"
    , 0 };
    return data;
}
static inline const char *source_shape(void) {
    static const char data[] = {
#embed "src/shaders/shape.glsl"
    , 0 };
    return data;
}
static inline const char *source_spark(void) {
    static const char data[] = {
#embed "src/shaders/spark.glsl"
    , 0 };
    return data;
}
static inline const char *source_wave(void) {
    static const char data[] = {
#embed "src/shaders/wave.glsl"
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
