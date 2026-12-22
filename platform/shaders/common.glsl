// Shared by every shader that lights or displaces something: the arena-wide light, trail and height maps.
uniform sampler2D u_light, u_trail, u_wave;
uniform float u_half;                       // the maps cover [-u_half, u_half] in both axes
vec2 map_uv(vec2 p){ return p/(2.0*u_half) + 0.5; }
float lum(vec3 c){ return max(c.r, max(c.g, c.b)); }
vec3 squash(vec3 c, float k){ return c/(1.0 + k*lum(c)); }
vec3 light_at(vec2 p){ return textureLod(u_light, map_uv(p), 0.0).rgb; }
float wave_at(vec2 p){ return textureLod(u_wave, map_uv(p), 0.0).r; }
// Which way the light comes from is the slope of its brightness: one buffer lights any number of things.
vec3 light_dir(vec2 p, float e){
  vec2 g = vec2(lum(light_at(p + vec2(e, 0.0))) - lum(light_at(p - vec2(e, 0.0))), lum(light_at(p + vec2(0.0, e))) - lum(light_at(p - vec2(0.0, e))));
  float m = lum(light_at(p)) + 0.05;
  return normalize(vec3(g/m*1.6, 0.55));
}
