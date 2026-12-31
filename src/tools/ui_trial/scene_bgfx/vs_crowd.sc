$input a_position, a_normal, a_texcoord0, i_data0, i_data1
$output v_normal, v_uv, v_shadow, v_tint
#include <bgfx_shader.sh>
uniform vec4 u_view_rows[8];
vec4 view(vec3 q) { vec4 p = vec4(q, 1.0); return vec4(dot(u_view_rows[0], p), dot(u_view_rows[1], p), dot(u_view_rows[2], p), dot(u_view_rows[3], p)); }
vec4 light(vec3 q) { vec4 p = vec4(q, 1.0); return vec4(dot(u_view_rows[4], p), dot(u_view_rows[5], p), dot(u_view_rows[6], p), dot(u_view_rows[7], p)); }
vec3 lit(vec3 p) { vec4 s = light(p); return vec3(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5, s.z); }
void main() {
  vec3 p = i_data0.xyz + a_position * i_data0.w;
  gl_Position = view(p); v_normal = a_normal; v_uv = a_texcoord0; v_shadow = lit(p); v_tint = i_data1.xyz;
}
