$input v_color0, v_texcoord0
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
uniform vec4 u_rule[2];
void main() {
  gl_FragColor = texture2D(s_picture, v_texcoord0) * v_color0 * u_rule[0] + u_rule[1];
}
