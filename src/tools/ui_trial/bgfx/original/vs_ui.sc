$input a_position, a_texcoord0, a_color0
$output v_texcoord0, v_texcoord1, v_texcoord2, v_color0
#include <bgfx_shader.sh>
uniform vec4 u_rule[2];
void main() {
  gl_Position = vec4(a_position.x / 960.0 - 1.0, 1.0 - a_position.y / 540.0, 0.0, 1.0);
  v_texcoord0 = vec3(a_texcoord0, 0.0);
  v_texcoord1 = u_rule[0];
  v_texcoord2 = u_rule[1];
  v_color0 = a_color0;
}
