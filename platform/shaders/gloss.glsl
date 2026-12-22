// All of the floor that is smooth, shaded in a map over the arena instead of per pixel: at full size this was the dearest
// thing in the frame. The floor adds the lines and the rim. Square roots are stored, so that 8 bits do where floats don't.
#ifdef VERT
layout(location=0) in vec2 a_pos;
out vec2 v_p;
void main(){ v_p = a_pos*u_half; gl_Position = vec4(a_pos, 0.0, 1.0); }
#else
in vec2 v_p;
layout(location=0) out vec4 o_a;            // colour, brightness of the lines
layout(location=1) out vec4 o_b;            // light on the lines
uniform vec3 u_eye, u_c_floor, u_c_sheen;   // world.c
uniform vec2 u_player;
void main(){
  float e = 2.0*u_half/256.0, h = wave_at(v_p);
  vec2 d = vec2(wave_at(v_p + vec2(e, 0.0)) - wave_at(v_p - vec2(e, 0.0)), wave_at(v_p + vec2(0.0, e)) - wave_at(v_p - vec2(0.0, e)));
  vec3 n = normalize(vec3(-d, 2.0*e)), v = normalize(u_eye - vec3(v_p, h));
  float slope = clamp(length(d)/(2.0*e), 0.0, 1.5);
  vec3 L = squash(light_smooth(v_p), 0.16), T = squash(textureLod(u_trail, map_uv(v_p), 0.0).rgb, 0.8), l = light_dir(v_p, 3.5);
  float ndl = max(dot(n, l), 0.0), spec = pow(max(dot(reflect(-l, n), v), 0.0), 10.0);
  // glossy smear: light a little further away along the view is seen reflected here
  vec2 away = -normalize(v.xy + 1e-5);
  vec3 G = squash(light_smooth(v_p + away*3.0) + light_smooth(v_p + away*7.0)*0.6, 0.2);
  float near = exp(-dot(v_p - u_player, v_p - u_player)*0.012);
  vec3 col = u_c_floor*(1.0 + 0.8*near);
  col += u_c_sheen*slope*(0.25 + max(n.y, 0.0))*0.8;                // the ripple itself catches a cold sheen
  col += L*0.080*(0.25 + ndl) + G*0.036 + L*spec*0.16;
  col += T*0.030;
  o_a = sqrt(vec4(col*0.4, (1.0 + near + 5.0*slope)*0.1)); o_b = vec4(sqrt((L*0.14 + T*0.08)*0.8), 1.0);
}
#endif
