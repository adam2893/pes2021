$input v_texcoord0, v_texcoord1, v_texcoord2, v_color0
#include <bgfx_shader.sh>
SAMPLER2D(s_picture, 0);
// Only a frame: the code in the compiled file is exchanged for the original's translated shader (see the trial's report).
void main() { gl_FragColor = texture2D(s_picture, v_texcoord0.xy) * v_color0 * v_texcoord1 + v_texcoord2 * v_texcoord0.z; }
