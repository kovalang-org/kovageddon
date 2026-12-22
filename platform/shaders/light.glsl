// Splats into the arena-wide maps. LIGHT: wide lights from blasts, charge, embers and the player, rebuilt every
// frame. Otherwise the trail map: what every instance leaves behind, fading over time.
uniform float u_half, u_gain;
#ifdef VERT
layout(location=0) in vec2 a_pos;
layout(location=3) in vec4 i_a;
layout(location=4) in vec4 i_b;
layout(location=5) in vec4 i_c;
out vec2 v_p; out vec3 v_col; out float v_ring;
void main(){
  float k = floor(i_b.y + 0.5), r = 0.0, g = 0.0; v_ring = 0.0; vec3 col = vec3(i_b.zw, i_c.x);
#ifdef LIGHT
  if (k == 0.0) { r = 13.0; g = 0.85; }
  else if (k == 4.0) { r = 1.6 + i_b.x*5.0; g = 0.35*min(i_c.y, 1.5); }
  else if (k == 5.0) { r = i_b.x*1.3 + 4.0; g = 0.75*min(i_c.y, 1.5); v_ring = i_b.x/r; }
  else if (k == 6.0) { r = 6.5; g = 0.8; }
  else if (k == 7.0) { r = i_b.x*1.5 + 2.0; g = 0.25 + 1.3*i_c.y; }
  else if (k == 10.0) { float e = 1.0 - i_c.y; r = i_b.x*(3.0 + 2.5*i_c.y); g = i_c.z*(e*e*2.1 + 5.0*exp(-i_c.y*14.0)); col = mix(mix(col, vec3(1.0, 0.55, 0.20), 0.25), vec3(1.0, 0.9, 0.75), 0.75*exp(-i_c.y*9.0)); }
#else
  if ((k >= 1.0 && k <= 3.0) || k == 8.0) { r = i_b.x*2.2; g = 0.25 + 0.75*min(i_c.y, 2.0); }
  else if (k == 0.0) { r = i_b.x*2.4; g = 3.0; }
  else if (k == 4.0) { r = i_b.x*2.0 + 0.4; g = 0.6*i_c.y; }
  else if (k == 10.0) { r = i_b.x*1.3; g = 2.5*(1.0 - i_c.y); }
#endif
  v_p = a_pos; v_col = col*g*u_gain;
  gl_Position = r > 0.0 ? vec4((i_a.xy + a_pos*r)/u_half, 0.0, 1.0) : vec4(2.0, 2.0, 2.0, 1.0);
}
#else
in vec2 v_p; in vec3 v_col; in float v_ring;
out vec4 o_col;
void main(){
  float r = length(v_p), a, edge = 1.0 - smoothstep(0.7, 1.0, r);
  if (v_ring > 0.0) { float d = (r - v_ring)*5.0; a = d < 0.0 ? exp(d*1.1) : exp(-d*d*4.0); }
  else a = 1.0/(1.0 + 14.0*r*r);
  o_col = vec4(v_col*a*edge, 0.0);
}
#endif
