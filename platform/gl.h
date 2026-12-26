#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#define SWARM_GLSL "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
#else
#define GL_GLEXT_PROTOTYPES
#include <GL/glcorearb.h>
#define SWARM_GLSL "#version 330 core\n"
#endif

// With a buffer bound, GL interprets an address as a byte offset.
static inline const void *buffer_offset(size_t offset) { return (const void *)offset; }
static inline void shader_source(GLuint shader, const char *text) { glShaderSource(shader, 1, &text, NULL); }
static inline void buffer_data(GLenum target, size_t bytes, const void *data, GLenum usage) { glBufferData(target, (GLsizeiptr)bytes, data, usage); }
#ifdef __EMSCRIPTEN__
static inline void timestamp(GLuint id) {}
static inline uint64_t query_result(GLuint id) { return 0; }
#else
static inline void timestamp(GLuint id) { glQueryCounter(id, GL_TIMESTAMP); }
static inline uint64_t query_result(GLuint id) { GLuint64 t; glGetQueryObjectui64v(id, GL_QUERY_RESULT, &t); return t; }
#endif
