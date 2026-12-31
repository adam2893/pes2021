$input v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
uniform vec4 u_rule;
vec3 two(vec2 uv, float i) { return texture2D(s_picture, uv + u_rule.xy * i).rgb + texture2D(s_picture, uv - u_rule.xy * i).rgb; }
void main() {
  gl_FragColor = vec4(texture2D(s_picture, v_uv).rgb * 0.227027 + two(v_uv, 1.0) * 0.194594 + two(v_uv, 2.0) * 0.121622 + two(v_uv, 3.0) * 0.054054 + two(v_uv, 4.0) * 0.016216, 1.0);
}
