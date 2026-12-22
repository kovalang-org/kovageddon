// Shared by every shader that lights or displaces something: the arena-wide light, trail and height maps.
uniform sampler2D u_light, u_trail, u_wave;
uniform float u_half;                       // the maps cover [-u_half, u_half] in both axes
vec2 map_uv(vec2 p){ return p/(2.0*u_half) + 0.5; }
float lum(vec3 c){ return max(c.r, max(c.g, c.b)); }
vec3 squash(vec3 c, float k){ return c/(1.0 + k*lum(c)); }
vec3 light_at(vec2 p){ return textureLod(u_light, map_uv(p), 0.0).rgb; }
// Cubic filter in four taps: the map is coarse, and plain bilinear shows its cells on the floor.
vec3 light_smooth(vec2 p){
  vec2 s = vec2(textureSize(u_light, 0)), q = map_uv(p)*s - 0.5, f = fract(q), i = floor(q);
  vec2 a = 1.0 - f, w0 = a*a*a/6.0, w1 = 2.0/3.0 - 0.5*f*f*(2.0 - f), w3 = f*f*f/6.0, w2 = 1.0 - w0 - w1 - w3, g0 = w0 + w1, g1 = w2 + w3;
  vec2 h0 = (i - 0.5 + w1/g0)/s, h1 = (i + 1.5 + w3/g1)/s;
  return (textureLod(u_light, h0, 0.0).rgb*g0.x + textureLod(u_light, vec2(h1.x, h0.y), 0.0).rgb*g1.x)*g0.y + (textureLod(u_light, vec2(h0.x, h1.y), 0.0).rgb*g0.x + textureLod(u_light, h1, 0.0).rgb*g1.x)*g1.y;
}
float wave_at(vec2 p){ return textureLod(u_wave, map_uv(p), 0.0).r; }
// Which way the light comes from is the slope of its brightness: one buffer lights any number of things.
vec3 light_dir(vec2 p, float e){
  vec2 g = vec2(lum(light_at(p + vec2(e, 0.0))) - lum(light_at(p - vec2(e, 0.0))), lum(light_at(p + vec2(0.0, e))) - lum(light_at(p - vec2(0.0, e))));
  float m = lum(light_at(p)) + 0.05;
  return normalize(vec3(g/m*1.6, 0.55));
}
