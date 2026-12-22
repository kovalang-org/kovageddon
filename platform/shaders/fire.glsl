// One layer of an explosion. glow carries its age 0..1: white-hot for the first frames, then the chain's
// colour, then torn apart by noise into dark smoke-like wisps. NOISE: writes the table the noise is read from, once.
uniform mat4 u_vp;
uniform vec3 u_right, u_up, u_eye;
uniform float u_gain;
#ifdef NOISE
#ifdef VERT
layout(location=0) in vec2 a_pos;
void main(){ gl_Position = vec4(a_pos, 0.0, 1.0); }
#else
out vec4 o_col;
float h2(vec2 p){ p = fract(p*vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x*p.y); }
void main(){ vec2 i = floor(gl_FragCoord.xy); o_col = vec4(h2(i - 256.0*step(208.0, i))); }    // covers -48..207, all the fire asks for
#endif
#elif defined(VERT)
layout(location=0) in vec2 a_pos;
layout(location=3) in vec4 i_a;  // x y z seed
layout(location=4) in vec4 i_b;
layout(location=5) in vec4 i_c;  // b age strength -
out vec2 v_p; out vec3 v_col; out float v_t, v_seed, v_str;
void main(){
  float t = i_c.y, e = 1.0 - t; v_t = t; v_seed = i_a.w; v_str = i_c.z;
  float r = i_b.x*(0.40 + 0.75*(1.0 - e*e*e*e));
  v_p = a_pos*1.25; v_col = vec3(i_b.zw, i_c.x);
  vec3 c = i_a.xyz + vec3(0.0, 0.0, 0.4 + 0.45*i_b.x + t*0.8);
  gl_Position = u_vp*vec4(c + (u_right*v_p.x + u_up*v_p.y)*r, 1.0);
}
#else
in vec2 v_p; in vec3 v_col; in float v_t, v_seed, v_str;
out vec4 o_col;
uniform sampler2D u_noise;
float vn(vec2 p){ vec2 i = floor(p), f = p - i; return textureLod(u_noise, (i + f*f*(3.0 - 2.0*f) + 0.5)/256.0, 0.0).r; }
void main(){
  float r = length(v_p); if (r > 1.25) discard;
  vec2 q = v_p/(r + 0.35)*(r*2.2 - v_t*1.6) + v_seed*17.0;         // noise streams outwards
  float f = vn(q*2.0)*0.58 + vn(q*4.6 + 3.1)*0.30 + vn(q*9.7)*0.12;
  float body = 1.0 - r + (f - 0.5)*(0.75 + 0.5*v_t) - v_t*v_t*0.85;
  float dens = smoothstep(0.02, 0.30, body), heat = clamp(body*1.15 + (f - 0.5)*1.3 + 0.16 - v_t*1.7, 0.0, 1.0);
  float flash = exp(-v_t*22.0);
  vec3 sat = v_col*v_col, amber = mix(sat, vec3(1.0, 0.30, 0.035), 0.38);          // squared: deeper than the sparks
  vec3 c = sat*0.055*(1.0 - v_t) + amber*smoothstep(0.05, 0.55, heat)*1.15 + mix(amber, vec3(1.0, 0.72, 0.38), 0.6)*smoothstep(0.50, 0.95, heat)*2.4;
  float core = exp(-r*r*7.0)*flash;
  c += vec3(1.0, 0.90, 0.75)*(core*7.0 + dens*flash*1.2);
  float a = max(dens*(1.0 - v_t*v_t), core);
  o_col = vec4(c*a*u_gain*v_str, clamp(a*mix(0.45, 0.85, clamp(heat + flash, 0.0, 1.0))*v_str, 0.0, 0.94));
}
#endif
