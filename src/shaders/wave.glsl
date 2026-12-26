// One 60 Hz step of the wave equation over the arena: r = height, g = velocity.
#ifdef VERT
layout(location=0) in vec2 a_pos;
out vec2 v_uv;
void main(){ v_uv = a_pos*0.5 + 0.5; gl_Position = vec4(a_pos, 0.0, 1.0); }
#else
in vec2 v_uv;
out vec4 o_col;
uniform vec4 u_hit[24]; uniform int u_hits; // x y radius strength
uniform float u_arena;
void main(){
  vec2 t = vec2(1.0/256.0); vec4 c = textureLod(u_wave, v_uv, 0.0);
  #define H(x,y) textureLod(u_wave, v_uv + vec2(x, y)*t, 0.0).r
  float lap = (H(1.,0.) + H(-1.,0.) + H(0.,1.) + H(0.,-1.))*0.6666 + (H(1.,1.) + H(-1.,1.) + H(1.,-1.) + H(-1.,-1.))*0.16667 - 3.3333*c.r;
  float v = (c.g + 0.30*lap - 0.006*c.r)*0.972; vec2 p = (v_uv*2.0 - 1.0)*u_half;
  for (int i = 0; i < u_hits; i++) { vec2 d = p - u_hit[i].xy; v -= u_hit[i].w*exp(-dot(d, d)/(u_hit[i].z*u_hit[i].z)); }
  float h = clamp(c.r + v, -2.5, 2.5);
  float m = 1.0 - smoothstep(u_arena - 2.0, u_arena + 1.0, length(p));
  o_col = vec4(h*m, v*m, 0.0, 1.0);
}
#endif
