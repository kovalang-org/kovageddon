// Every HUD mark is a capsule with a core and a glow, written with MAX blending so overlaps never brighten.
uniform vec2 u_size;
#ifdef VERT
layout(location=0) in vec2 a_pos;
layout(location=3) in vec4 i_a;  // x0 y0 x1 y1 in pixels, y down
layout(location=4) in vec4 i_b;  // half width, glow radius, shadow, unused
layout(location=5) in vec4 i_c;  // rgba
out vec2 v_p; flat out vec4 v_s; flat out vec4 v_b; flat out vec4 v_col;
void main(){
  vec2 d = i_a.zw - i_a.xy; float len = length(d); d = len > 1e-4 ? d/len : vec2(1.0, 0.0);
  float e = i_b.x + max(i_b.y, 1.0)*2.2 + 1.5;
  vec2 mid = (i_a.xy + i_a.zw)*0.5;
  v_p = mid + d*a_pos.x*(len*0.5 + e) + vec2(-d.y, d.x)*a_pos.y*e;
  v_s = i_a; v_b = i_b; v_col = i_c;
  gl_Position = vec4(v_p.x/u_size.x*2.0 - 1.0, 1.0 - v_p.y/u_size.y*2.0, 0.0, 1.0);
}
#else
in vec2 v_p; flat in vec4 v_s; flat in vec4 v_b; flat in vec4 v_col;
out vec4 o_col;
void main(){
  vec2 pa = v_p - v_s.xy, ba = v_s.zw - v_s.xy;
  float h = clamp(dot(pa, ba)/max(dot(ba, ba), 1e-6), 0.0, 1.0);
  float d = length(pa - ba*h) - v_b.x;
  float core = 1.0 - smoothstep(-0.6, 0.6, d);
  float x = max(d, 0.0)/max(v_b.y, 0.5);
  float glow = v_b.y > 0.0 ? exp(-x*2.0)*0.42*(1.0 - smoothstep(1.6, 2.2, x)) : 0.0;
  vec3 c = v_col.rgb*max(core, glow*glow + glow*0.35);
  float sh = max(core, v_b.z*exp(-x*1.3)*(1.0 - smoothstep(1.4, 2.2, x)));
  o_col = vec4(c, sh)*v_col.a;
}
#endif
