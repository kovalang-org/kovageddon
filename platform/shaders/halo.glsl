// A soft camera-facing glow for the few things that must be found at a glance (player, pickups), and the player's ribbon.
uniform mat4 u_vp;
#ifdef VERT
layout(location=0) in vec3 a_pos;
layout(location=1) in vec2 a_uv;
layout(location=2) in vec4 a_col;
out vec2 v_uv; out vec4 v_col;
void main(){ v_uv = a_uv; v_col = a_col; gl_Position = u_vp*vec4(a_pos, 1.0); }
#else
in vec2 v_uv; in vec4 v_col;
out vec4 o_col;
void main(){
  float r = dot(v_uv, v_uv);
  float a = v_col.a*exp(-r*4.0)*(1.0 - smoothstep(0.7, 1.0, r));
  o_col = vec4(v_col.rgb*a, clamp(a*0.25, 0.0, 1.0));
}
#endif
