// Shock fronts and the charge preview, as signed distances on the ground.
// Premultiplied with a small alpha so that a hundred overlapping rings settle at their own hue.
uniform mat4 u_vp;
uniform float u_time, u_px, u_gain, u_flat; // u_flat: 1 when drawn on the light map instead of the floor
#ifdef VERT
layout(location=0) in vec2 a_pos;
layout(location=3) in vec4 i_a;
layout(location=4) in vec4 i_b;
layout(location=5) in vec4 i_c;
out vec2 v_p; out vec3 v_col; out float v_r, v_glow, v_kind;
void main(){
  float ext = i_b.x*1.08 + 1.0;
  v_p = a_pos*ext; v_r = i_b.x; v_col = vec3(i_b.zw, i_c.x); v_glow = i_c.y; v_kind = i_b.y;
  gl_Position = u_vp*vec4(i_a.xy + v_p, i_a.z + 0.06, 1.0);
}
#else
in vec2 v_p; in vec3 v_col; in float v_r, v_glow, v_kind;
out vec4 o_col;
void main(){
  float r = length(v_p), d = r - v_r, fw = max(fwidth(r), 1e-4), a, white = 0.0;
  if (v_kind < 5.5) {
    float w = 0.05 + 0.012*v_r;
    float line = 1.0 - smoothstep(w, w + max(fw, 0.10), abs(d));
    float wake = d < 0.0 ? exp(d*4.0/(0.5 + 0.35*v_r)) : exp(-d*6.0);
    a = clamp(v_glow, 0.0, 2.0)*(line*0.9 + wake*wake*0.26); white = line*0.45*clamp(v_glow, 0.0, 1.0);
  } else {
    float ang = atan(v_p.y, v_p.x), w = max(0.07, 1.2*u_px);
    float line = 1.0 - smoothstep(w, w + fw, abs(d));
    float seg = smoothstep(0.18, 0.22, abs(fract(ang*24.0/6.28318 + u_time*0.5) - 0.5));
    float inner = 1.0 - smoothstep(w*0.6, w*0.6 + fw, abs(r - v_r*0.93));
    float pull = 0.5 + 0.5*cos((r/max(v_r, 0.01) + u_time*1.8)*18.0);           // ripples drawn inwards while charging
    float fill = d < 0.0 ? 0.02 + (0.05*pull + 0.12)*pow(r/max(v_r, 0.01), 5.0) : 0.0;
    a = (0.30 + 0.7*v_glow)*(line*1.4 + inner*seg*0.6 + fill); white = line*0.3;
  }
  a *= u_gain;
  o_col = vec4(mix(v_col, vec3(1.0), white)*a, clamp(a*0.45, 0.0, 1.0));
}
#endif
