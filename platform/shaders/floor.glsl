// The arena: a dark glossy disc, displaced by the wave simulation and lit only by what happens on it.
uniform mat4 u_vp;
uniform float u_arena;
#ifdef VERT
layout(location=0) in vec2 a_pos;
out vec2 v_p; out float v_h;
void main(){
  v_p = a_pos*(u_arena + 1.6); v_h = wave_at(v_p);
  gl_Position = u_vp*vec4(v_p, v_h, 1.0);
}
#else
in vec2 v_p; in float v_h;
out vec4 o_col;
uniform float u_time, u_danger, u_hurt;
uniform vec3 u_eye;
uniform vec2 u_player;
float grid(vec2 p, float cell, float width){
  vec2 q = p/cell, fw = fwidth(q), dw = max(vec2(width/cell), fw);
  vec2 g = abs(fract(q - 0.5) - 0.5);
  vec2 l = (1.0 - smoothstep(dw*0.5, dw*0.5 + fw, g))*clamp(vec2(width/cell)/dw, 0.0, 1.0);
  l = mix(l, vec2(width/cell), clamp(fw*2.0 - 1.0, 0.0, 1.0));
  return max(l.x, l.y);
}
float hash(vec2 p){ return fract(sin(dot(p, vec2(41.3, 289.1)))*43758.5453); }
void main(){
  float r = length(v_p), e = 2.0*u_half/256.0;
  if (r > u_arena + 1.5) discard;
  float hx = wave_at(v_p + vec2(e, 0.0)) - wave_at(v_p - vec2(e, 0.0)), hy = wave_at(v_p + vec2(0.0, e)) - wave_at(v_p - vec2(0.0, e));
  vec3 n = normalize(vec3(-hx, -hy, 2.0*e)), v = normalize(u_eye - vec3(v_p, v_h));
  float slope = clamp(length(vec2(hx, hy))/(2.0*e), 0.0, 1.5);
  vec2 cell = floor(v_p/4.0); float tile = hash(cell);                           // panels differ slightly in gloss
  vec3 L = squash(light_at(v_p), 0.16), T = squash(texture(u_trail, map_uv(v_p)).rgb, 0.8);
  vec3 l = light_dir(v_p, 2.5);
  float ndl = max(dot(n, l), 0.0), spec = pow(max(dot(reflect(-l, n), v), 0.0), 10.0);
  // glossy smear: light a little further away along the view is seen reflected here
  vec2 away = -normalize(v.xy + 1e-5);
  vec3 G = squash(light_at(v_p + away*3.0) + light_at(v_p + away*7.0)*0.6, 0.2);
  float minor = grid(v_p, 2.0, 0.040), major = grid(v_p, 8.0, 0.085);
  float near = exp(-dot(v_p - u_player, v_p - u_player)*0.012);
  vec3 col = vec3(0.0009, 0.0017, 0.0052)*(0.85 + 0.3*tile + 0.8*near);
  col += vec3(0.05, 0.10, 0.20)*slope*(0.25 + max(n.y, 0.0))*0.8;                // the ripple itself catches a cold sheen
  col += L*(0.075 + 0.012*tile)*(0.25 + ndl) + G*(0.030 + 0.012*tile) + L*spec*0.16;
  col += T*0.030;
  vec3 gc = vec3(0.0045, 0.014, 0.034)*(1.0 + near + 5.0*slope);
  col += minor*(gc*0.7 + L*0.14 + T*0.08) + major*(gc*2.2 + L*0.30 + T*0.20);
  float ed = r - u_arena, fe = fwidth(r), ang = atan(v_p.y, v_p.x);
  vec3 ec = mix(vec3(0.10, 0.62, 1.0), vec3(1.0, 0.12, 0.30), clamp(u_danger*0.6 + u_hurt, 0.0, 1.0));
  float ln = 1.0 - smoothstep(0.10, 0.10 + fe, abs(ed)), rim = 1.0 - smoothstep(0.05, 0.05 + fe, abs(ed - 1.35));
  float tick = smoothstep(0.30, 0.34, abs(fract(ang*u_arena/6.2832*0.5 + u_time*0.15) - 0.5))*step(0.4, ed)*step(ed, 1.0);
  col += ec*(ln*1.05 + rim*0.22 + tick*0.25 + 0.045*exp(-abs(ed)*0.6)) + L*ln;
  o_col = vec4(col, 1.0);
}
#endif
