// The common subset of OpenGL 3.3 core and OpenGL ES 3.0 (WebGL2).
#ifndef SWARM_GL_H
#define SWARM_GL_H
#if defined(__EMSCRIPTEN__)
#include <GLES3/gl3.h>
#define SWARM_GLSL "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\n"
#else
#include "external/glad.h"   // raylib's loader: raylib itself defines the function pointers
#define SWARM_GLSL "#version 330 core\n"
#undef glDepthRangef
#define glDepthRangef(a, b) glDepthRange(a, b)   // the other needs 4.1
#endif
#endif
