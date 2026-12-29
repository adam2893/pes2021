$input v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
uniform vec4 u_rule;
void main() { gl_FragColor = texture2DLod(s_picture, v_uv * u_rule.xy, u_rule.z); }
