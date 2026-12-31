$input v_normal, v_uv, v_shadow, v_tint
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
SAMPLER2DSHADOW(s_shade, 1);
void main() {
  float light = 0.0;
  for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) light += shadow2D(s_shade, vec3(v_shadow.xy + vec2(float(x), float(y)) / 2048.0, v_shadow.z - 0.002)) / 9.0;
  vec3 n = normalize(v_normal);
  gl_FragData[0] = vec4(texture2D(s_picture, v_uv).rgb * v_tint * (0.35 + 1.4 * light * saturate(dot(n, normalize(vec3(-20.0, 40.0, -15.0))))), 1.0);
  gl_FragData[1] = vec4(n * 0.5 + 0.5, 1.0);
}
