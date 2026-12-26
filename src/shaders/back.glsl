// Behind play: a dim field of columns far below the disc, and dust drifting between. Both only give depth.
uniform mat4 u_vp;
uniform float u_time, u_arena, u_px;
uniform vec3 u_eye;
uniform vec3 u_c_face, u_c_edge, u_c_win_a, u_c_win_b, u_c_dust;   // world.c
#ifdef VERT
#ifdef DUST
layout(location=0) in vec2 a_pos;
layout(location=3) in vec4 i_a;
out vec2 v_p; out float v_a;
void main(){
  vec3 c = i_a.xyz + vec3(sin(u_time*0.11 + i_a.w*6.0), cos(u_time*0.09 + i_a.w*9.0), sin(u_time*0.13 + i_a.w*4.0))*3.0;
  vec4 q = u_vp*vec4(c, 1.0); float r = (0.05 + 0.11*fract(i_a.w*7.0));
  v_p = a_pos; v_a = 0.10 + 0.22*fract(i_a.w*13.0);
  vec3 right = vec3(1.0, 0.0, 0.0), up = normalize(cross(u_eye - c, right));
  gl_Position = u_vp*vec4(c + (right*a_pos.x + up*a_pos.y)*r, 1.0);
}
#else
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=3) in vec4 i_a;  // x y top halfwidth
out vec3 v_w, v_n; out vec2 v_l; out float v_seed, v_top;
void main(){
  v_w = vec3(i_a.xy + a_pos.xy*i_a.w, i_a.z + (a_pos.z - 1.0)*45.0); v_n = a_nrm; v_top = i_a.z; v_seed = fract(i_a.x*0.137 + i_a.y*0.311);
  v_l = abs(a_nrm.z) > 0.5 ? a_pos.xy : vec2(a_nrm.x != 0.0 ? a_pos.y : a_pos.x, 0.0);
  gl_Position = u_vp*vec4(v_w, 1.0);
}
#endif
#else
out vec4 o_col;
#ifdef DUST
in vec2 v_p; in float v_a;
void main(){ float a = exp(-dot(v_p, v_p)*4.0)*v_a; o_col = vec4(u_c_dust*a, 0.0); }
#else
in vec3 v_w, v_n; in vec2 v_l; in float v_seed, v_top;
void main(){
  float depth = max(v_top - v_w.z, 0.0), r = length(v_w.xy);      // max: a face seen edge-on is sampled outside itself, and would flare
  vec3 L = light_at(v_w.xy*min(1.0, u_arena*0.95/r));                           // blasts reach the first columns
  float up = max(v_n.z, 0.0), face = 0.25 + 0.75*max(dot(v_n, normalize(vec3(-v_w.xy, 20.0))), 0.0);
  vec2 q = abs(v_l); float fw = fwidth(v_l.x) + fwidth(v_l.y);
  float edge = smoothstep(1.0 - 0.035 - fw, 1.0 - 0.02, max(q.x, q.y));
  float far = exp(-max(r - u_arena, 0.0)*0.016)*exp(v_top*0.022);
  vec3 c = u_c_face*face*exp(-depth*0.07);
  c += u_c_edge*edge*exp(-depth*0.10)*(up > 0.5 ? 1.0 : 0.6);
  float win = step(0.93, fract(sin(floor(depth*0.8)*12.9 + v_seed*78.2)*4375.5))*step(up, 0.5)*step(q.x, 0.55);
  c += mix(u_c_win_a, u_c_win_b, step(0.5, v_seed))*win*exp(-depth*0.05);
  c += L*0.02*face*exp(-max(r - u_arena, 0.0)*0.06)*exp(-depth*0.10);
  o_col = vec4(c*far, 1.0);
}
#endif
#endif
