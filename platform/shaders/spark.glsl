// Camera-facing streaks: embers, and the short tails behind the swarm (TAIL).
uniform mat4 u_vp;
uniform vec3 u_eye;
uniform float u_gain, u_px;
#ifdef VERT
layout(location=0) in vec2 a_pos;
layout(location=3) in vec4 i_a;
layout(location=4) in vec4 i_b;
layout(location=5) in vec4 i_c;
out vec2 v_p; out vec3 v_col; out float v_glow;
void main(){
  vec3 dir = vec3(cos(i_a.w), sin(i_a.w), 0.0), c = i_a.xyz;
#ifdef TAIL
  float len = i_b.x*(0.5 + clamp(i_c.w*0.11, 0.0, 2.4)), wid = i_b.x*0.50;
  c += vec3(0.0, 0.0, 0.10 + 0.45*i_b.x + wave_at(c.xy)*0.9) - dir*i_b.x*0.3; v_glow = clamp(i_c.w*0.12, 0.0, 1.0)*(0.5 + 0.5*min(i_c.y, 1.5));
  float back = 1.0;
#else
  float g = clamp(i_c.y, 0.0, 2.0);
  float len = i_b.x*(1.2 + 2.6*g), wid = max(i_b.x*0.42, 1.5*u_px);
  c.z += 0.25; v_glow = g;
  float back = 0.55;
#endif
  vec3 side = normalize(cross(dir, u_eye - c));
  v_p = a_pos; v_col = vec3(i_b.zw, i_c.x);
  gl_Position = u_vp*vec4(c + dir*(a_pos.x - back)*len + side*a_pos.y*wid, 1.0);
}
#else
in vec2 v_p; in vec3 v_col; in float v_glow;
out vec4 o_col;
void main(){
  float t = v_p.x*0.5 + 0.5;                                      // 0 at the tail, 1 at the head
#ifdef TAIL
  float y = abs(v_p.y)/max(t, 0.02), a = exp(-y*y*3.0)*t*t*(1.0 - smoothstep(0.9, 1.0, abs(v_p.y)))*v_glow*u_gain;
  o_col = vec4(v_col*a*0.55, clamp(a*0.5, 0.0, 1.0));
#else
  float taper = smoothstep(0.0, 0.85, t)*(1.0 - smoothstep(0.88, 1.0, t));
  float y = abs(v_p.y)/max(taper, 0.02);
  float a = exp(-y*y*3.5)*taper*(1.0 - smoothstep(0.9, 1.0, abs(v_p.y))), core = exp(-y*y*22.0)*t*t;
  a *= v_glow*u_gain;
  o_col = vec4(v_col*v_col*a*1.9 + (v_col*0.7 + 0.3)*core*a*1.8, clamp(a*0.55, 0.0, 1.0));
#endif
}
#endif
