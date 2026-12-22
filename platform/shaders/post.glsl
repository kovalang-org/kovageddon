// Full-screen passes; the mode is chosen when compiling: DOWN (FIRST: the first of them), UP, FADE, SKY or FINAL.
#ifdef VERT
layout(location=0) in vec2 a_pos;
out vec2 v_uv;
void main(){ v_uv = a_pos*0.5 + 0.5; gl_Position = vec4(a_pos, 0.0, 1.0);
#ifdef SKY
  gl_Position.z = 1.0;            // behind everything
#endif
}
#else
in vec2 v_uv;
out vec4 o_col;
uniform sampler2D u_tex;
uniform vec2 u_texel;
uniform float u_k;
#ifdef DOWN
#ifdef FIRST
vec3 s(float x, float y){ vec3 c = min(texture(u_tex, v_uv + vec2(x, y)*u_texel).rgb, vec3(16.0)); return c*smoothstep(0.10, 1.1, max(c.r, max(c.g, c.b))); }   // keeps only what is bright
float kw(vec3 c){ return 1.0/(1.0 + max(c.r, max(c.g, c.b))); }
void main(){  // from full size to half: four taps of 2x2 see every pixel, the levels below do the smoothing; single hot pixels weigh less
  vec3 j=s(-1.,1.),k=s(1.,1.),l=s(-1.,-1.),m=s(1.,-1.);
  float a=kw(j),b=kw(k),c=kw(l),d=kw(m); o_col = vec4((j*a+k*b+l*c+m*d)/(a+b+c+d), 1.0);
}
#else
vec3 s(float x, float y){ return texture(u_tex, v_uv + vec2(x, y)*u_texel).rgb; }
void main(){  // 13 taps in five overlapping boxes
  vec3 a=s(-2.,2.),b=s(0.,2.),c=s(2.,2.),d=s(-2.,0.),e=s(0.,0.),f=s(2.,0.),g=s(-2.,-2.),h=s(0.,-2.),i=s(2.,-2.);
  vec3 j=s(-1.,1.),k=s(1.,1.),l=s(-1.,-1.),m=s(1.,-1.);
  vec3 q0=(j+k+l+m)*.25,q1=(a+b+d+e)*.25,q2=(b+c+e+f)*.25,q3=(d+e+g+h)*.25,q4=(e+f+h+i)*.25;
  o_col = vec4(q0*.5 + (q1+q2+q3+q4)*.125, 1.0);
}
#endif
#endif
#ifdef UP
vec3 s(float x, float y){ return texture(u_tex, v_uv + vec2(x, y)*u_texel).rgb; }
void main(){  // a soft 3x3 tent; between the texels, four taps are as good as nine
  const float o = 0.7071; o_col = vec4((s(-o,-o) + s(o,-o) + s(-o,o) + s(o,o))*0.25, u_k);
}
#endif
#ifdef SKY
uniform vec3 u_sky;
void main(){ o_col = vec4(u_sky, 1.0); }
#endif
#ifdef FADE
void main(){ o_col = vec4(0.0, 0.0, 0.0, u_k); }
#endif
#ifdef FINAL
uniform sampler2D u_bloom, u_hud;
uniform float u_ca, u_flash, u_dim, u_hurt, u_time, u_aspect, u_drain, u_tan;
uniform vec3 u_eye, u_fwd, u_right, u_up;
uniform vec4 u_shock[4]; uniform int u_shocks;   // x y radius strength, in the arena
vec3 hdr(vec2 uv){ return texture(u_tex, uv).rgb + texture(u_bloom, uv).rgb*u_k; }
void main(){
  vec2 uv = v_uv, q = v_uv - 0.5, a = q*vec2(min(u_aspect, 1.6), 1.0); float r2 = dot(a, a), lens = 0.0;
  if (u_shocks > 0) {                                               // refraction: bend the picture along each shock front
    vec2 nd = (v_uv*2.0 - 1.0)*vec2(u_aspect, 1.0)*u_tan; vec3 d = u_fwd + u_right*nd.x + u_up*nd.y;
    vec2 p = u_eye.xy - d.xy*(u_eye.z/min(d.z, -1e-3));
    for (int i = 0; i < u_shocks; i++) {
      vec2 w = p - u_shock[i].xy; float r = length(w) + 1e-3, x = (r - u_shock[i].z)/(1.2 + 0.10*u_shock[i].z);
      float k = u_shock[i].w*exp(-x*x)*(0.6 - x);
      vec3 wd = vec3(w/r, 0.0); uv -= vec2(dot(wd, u_right)/u_aspect, dot(wd, u_up))*k*0.030; lens += u_shock[i].w*exp(-x*x);
    }
  }
  vec2 o = q*(r2*u_ca + 0.0008*min(lens, 1.0));
  vec3 c = hdr(uv);
  if (max(abs(o.x), abs(o.y))*float(textureSize(u_tex, 0).x) > 0.2) c = vec3(hdr(uv + o).r, c.g, hdr(uv - o).b);
  c *= 1.0 + 0.45*u_flash;
  c *= 1.0 - smoothstep(0.10, 0.85, r2)*0.72;                       // vignette
  float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = max(mix(vec3(y)*vec3(0.80, 0.95, 1.20), c, 1.06*(1.0 - 0.88*u_drain)), 0.0)*u_dim*(1.0 - 0.45*u_drain);
  c += vec3(0.50, 0.01, 0.05)*u_hurt*smoothstep(0.06, 0.55, r2);
  // tone map on the largest channel so that a pile of magenta stays magenta; only the very hottest goes white
  float m = max(c.r, max(c.g, c.b)) + 1e-5, t = 1.0 - exp(-m*1.10);
  c *= t/m;
  c = mix(c, vec3(t), smoothstep(2.6, 9.0, m)*0.75);
  c = c*c*(0.35*c + 0.0) + c*(1.0 - 0.35*c*c);                       // a little more punch above the middle
  c = pow(c, vec3(1.0/2.2));
  vec4 h = texture(u_hud, v_uv);
  c = c*(1.0 - 0.72*h.a) + h.rgb;
  float n = fract(sin(dot(gl_FragCoord.xy + fract(u_time)*61.0, vec2(12.9898, 78.233)))*43758.5453);
  o_col = vec4(c + (n - 0.5)/160.0, 1.0);
}
#endif
#endif
