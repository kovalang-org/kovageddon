// Lit low-poly solids: the swarm, the player, pickups and flying shards. Opaque on purpose: thousands of
// No "flat" varyings, here or in hud.glsl: on an iPhone what uses them may not be drawn at all. Constant values come through anyway.
// them occlude each other instead of adding up to white.
uniform mat4 u_vp;
uniform float u_time, u_mirror, u_px;       // u_px: world units per pixel at the camera target
uniform vec3 u_eye;
#ifdef VERT
layout(location=0) in vec3 a_pos;
layout(location=1) in vec3 a_nrm;
layout(location=2) in vec3 a_edge;
layout(location=3) in vec4 i_a; // x y z angle
layout(location=4) in vec4 i_b; // scale kind r g
layout(location=5) in vec4 i_c; // b glow lean speed
out vec3 v_edge, v_nrm, v_col, v_world, v_light, v_ldir; out float v_glow, v_scale; out float v_kind; out float v_life;
void rot(inout vec3 a, inout vec3 b, float t, int axis){
  float c = cos(t), s = sin(t); mat2 m = mat2(c, s, -s, c);
  if (axis == 0) { a.yz = m*a.yz; b.yz = m*b.yz; } else if (axis == 1) { a.xz = m*a.xz; b.xz = m*b.xz; } else { a.xy = m*a.xy; b.xy = m*b.xy; }
}
void main(){
  float k = i_b.y, ang = i_a.w, ph = i_a.x*0.83 + i_a.y*0.61, lift = 0.10 + 0.55*i_b.x;
  vec3 p = a_pos, n = a_nrm;
  if (k > 8.5) { rot(p, n, i_c.z, 0); lift = 0.0; }                              // shards tumble
  else if (k > 5.5 && k < 7.5) { ang = u_time*2.4; lift += 0.25 + 0.2*sin(u_time*3.0); }    // pickups turn and float
  else {
    float swim = k < 0.5 ? 0.0 : 1.0;
    rot(p, n, -i_c.z + swim*0.30*sin(u_time*(k > 2.5 ? 3.0 : 8.0) + ph), 0);    // bank into the turn, and swim
    rot(p, n, swim*0.12*sin(u_time*5.0 + ph*1.7), 1);
    ang += swim*0.10*sin(u_time*8.0 + ph + 1.5);
    lift += swim*(0.22 + 0.30*sin(u_time*2.6 + i_a.x*0.55 + i_a.y*0.38) + 0.14*sin(u_time*4.1 - i_a.x*0.9 + i_a.y*1.3));   // swells run through the pack
    p.x *= 1.0 + 0.10*clamp(i_c.w*0.08, 0.0, 1.5)*swim;
  }
  rot(p, n, ang, 2);
  float size = i_b.x;
  if (k > 0.5 && k < 8.5) size *= clamp(4.6*u_px/size, 1.0, 1.4);               // far out, never thinner than a few pixels
  vec3 w = i_a.xyz + p*size + vec3(0.0, 0.0, lift);
  w.z += wave_at(i_a.xy)*0.9;
  v_world = w; v_nrm = n; v_edge = a_edge; v_col = vec3(i_b.zw, i_c.x); v_glow = i_c.y; v_scale = i_b.x; v_kind = k;
  v_light = squash(light_at(w.xy), 0.12); v_ldir = light_dir(w.xy, 2.2);
  // Density comes from the trail map: the inside of a pack falls dark and its outline burns, so it reads as one body.
  v_life = 1.0;
  if (k > 0.5 && k < 8.5 && (k < 5.5 || k > 7.5)) {
    #define D(o) lum(textureLod(u_trail, map_uv(i_a.xy + o), 0.0).rgb)
    float d = D(vec2(0.0)), e = 1.6; vec2 g = vec2(D(vec2(e, 0.0)) - D(vec2(-e, 0.0)), D(vec2(0.0, e)) - D(vec2(0.0, -e)));
    float border = clamp(length(g)/(d + 0.10)*1.1, 0.0, 1.0), deep = clamp(d*1.1, 0.0, 1.0);
    v_life = mix(1.0, mix(0.34, 1.35, border), deep)*(0.66 + 0.64*smoothstep(2.0, 13.0, i_c.w));
  }
  if (u_mirror > 0.5) w.z = -w.z;
  gl_Position = u_vp*vec4(w, 1.0);
}
#else
in vec3 v_edge, v_nrm, v_col, v_world, v_light, v_ldir; in float v_glow, v_scale; in float v_kind; in float v_life;
out vec4 o_col;
void main(){
  vec3 n = normalize(v_nrm), v = normalize(u_eye - v_world), l = normalize(v_ldir);
  float g = clamp(v_glow, 0.0, 4.0);
  float doom = clamp(g - 1.0, 0.0, 1.0);                                       // lit fuse
  vec3 hot = mix(v_col, vec3(1.0, 0.75, 0.45), doom*0.30);
  if (v_kind > 8.5) {                                                           // a shard: a cooling chip of metal
    vec3 c = v_col*(0.10 + 0.25*max(n.z, 0.0)) + v_light*(0.25 + 0.75*max(dot(n, l), 0.0))*(0.25 + v_col*0.6);
    c += mix(v_col, vec3(1.0, 0.9, 0.75), clamp(g - 0.8, 0.0, 1.0))*g*1.5;
    o_col = vec4(c, 1.0); return;
  }
  float hero = v_kind < 0.5 ? 1.0 : 0.0;
  float d = min(v_edge.x, min(v_edge.y, v_edge.z))*v_scale;
  float w = max(0.032*sqrt(max(v_scale, 0.2)), 0.75*u_px), fw = max(fwidth(d), 1e-5);
  float line = 1.0 - smoothstep(w - fw*0.5, w + fw, d);
  float key = max(dot(n, normalize(vec3(-0.45, 0.35, 0.80))), 0.0);
  float fres = pow(1.0 - max(dot(n, v), 0.0), 3.0);
  float ndl = max(dot(n, l), 0.0);
  float spec = pow(max(dot(n, normalize(l + v)), 0.0), 24.0);
  float contact = smoothstep(-0.05, 0.9, v_world.z/max(v_scale, 0.3));          // darker towards the floor: packs get depth
  vec3 alb = v_col*v_col*0.50 + vec3(0.012, 0.012, 0.022);
  vec3 c = alb*(0.03 + 0.55*key*key)*contact + v_col*v_col*fres*0.22;
  float back = max(dot(n, normalize(vec3(0.35, 0.90, 0.28))), 0.0);
  c = c*v_life + vec3(0.10, 0.16, 0.55)*back*back*(0.35 + 0.45*v_life);            // a cold light from beyond the arena
  c += v_light*(alb*1.6 + 0.16)*(0.06 + 1.7*ndl*ndl)*contact + v_light*spec*1.8;
  c += v_col*v_col*0.05*g + hot*hot*doom*0.55;
  c += hero*(v_col*(0.55 + 0.9*key) + vec3(0.25, 0.30, 0.32)*key);
  vec3 edge = mix(v_col*v_col, hot, clamp(g, 0.0, 1.0))*(0.08 + 0.95*min(g*g, 1.6))*v_life*mix(0.35, 1.0, contact) + hero*vec3(0.9, 1.1, 1.2) + v_light*(0.10 + 0.5*ndl);
  c = mix(c, edge, line*mix(0.80, 1.0, hero));
  if (u_mirror > 0.5) c *= 0.34*exp(-max(v_world.z, -0.5)*0.9);       // max: a face seen edge-on is sampled outside itself, and would flare
  o_col = vec4(c, 1.0);
}
#endif
