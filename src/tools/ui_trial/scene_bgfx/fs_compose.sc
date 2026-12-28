$input v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
SAMPLER2D(s_normals, 1);
SAMPLER2D(s_glow, 2);
void main() {
  vec3 c = texture2D(s_picture, v_uv).rgb * (0.8 + 0.2 * texture2D(s_normals, v_uv).y) + texture2D(s_glow, v_uv).rgb * 0.7;
  gl_FragColor = vec4(pow(c / (1.0 + c), vec3_splat(1.0 / 2.2)), 1.0);
}
