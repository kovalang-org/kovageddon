// The arena: a dark glossy disc, displaced by the wave simulation and lit only by what happens on it (gloss.glsl).
uniform mat4 u_vp;
uniform float u_arena;
#ifdef VERT
layout(location=0) in vec2 a_pos;
out vec2 v_p;
void main(){
  v_p = a_pos*(u_arena + 1.6); v_p *= min(1.0, (u_arena + 1.5)/max(length(v_p), 1e-3));      // round: the outermost points move onto the edge
  gl_Position = u_vp*vec4(v_p, wave_at(v_p), 1.0);
}
#else
in vec2 v_p;
out vec4 o_col;
uniform float u_time, u_danger, u_hurt;
uniform vec3 u_c_grid, u_c_rim;    // world.c
uniform sampler2D u_gloss_a, u_gloss_b;
// Lines of two weights; f is the size of a pixel.
float grid(vec2 p, vec2 f, float cell, float width){
  vec2 q = p/cell, fw = f/cell, dw = max(vec2(width/cell), fw);
  vec2 g = abs(fract(q - 0.5) - 0.5);
  vec2 l = (1.0 - smoothstep(dw*0.5, dw*0.5 + fw, g))*clamp(vec2(width/cell)/dw, 0.0, 1.0);
  l = mix(l, vec2(width/cell), clamp(fw*2.0 - 1.0, 0.0, 1.0));
  return max(l.x, l.y);
}
void main(){
  vec2 uv = map_uv(v_p), f = fwidth(v_p); float r = length(v_p), ed = r - u_arena, fe = fwidth(r);
  vec4 a = textureLod(u_gloss_a, uv, 0.0), b = textureLod(u_gloss_b, uv, 0.0); a *= a; b *= b;
  vec3 gc = u_c_grid*a.a*10.0, col = a.rgb*2.5;
  col += grid(v_p, f, 2.0, 0.040)*(gc*0.45 + b.rgb*1.25) + grid(v_p, f, 8.0, 0.085)*(gc*2.2 + b.rgb*2.75);
  if (ed > -14.0) {
    vec3 ec = mix(u_c_rim, vec3(1.0, 0.12, 0.30), clamp(u_danger*0.6 + u_hurt, 0.0, 1.0));
    float ln = 1.0 - smoothstep(0.10, 0.10 + fe, abs(ed)), rim = 1.0 - smoothstep(0.05, 0.05 + fe, abs(ed - 1.35)), tick = 0.0;
    if (ed >= 0.4 && ed <= 1.0) tick = smoothstep(0.30, 0.34, abs(fract(atan(v_p.y, v_p.x)*u_arena/6.2832*0.5 + u_time*0.15) - 0.5));
    col += ec*(ln*1.05 + rim*0.22 + tick*0.25 + 0.045*exp(-abs(ed)*0.6)) + squash(light_at(v_p), 0.16)*ln;
  }
  o_col = vec4(col, 1.0);
}
#endif
