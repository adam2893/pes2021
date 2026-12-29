$input v_uv
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
void main() { gl_FragColor = vec4(max(texture2D(s_picture, v_uv).rgb - 0.6, 0.0), 1.0); }
