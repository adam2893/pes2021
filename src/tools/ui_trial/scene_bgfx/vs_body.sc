$input a_position, a_normal, a_texcoord0, a_indices, a_weight
$output v_normal, v_uv, v_shadow, v_tint
#include <bgfx_shader.sh>
uniform vec4 u_view_rows[8];
vec4 view(vec3 q) { vec4 p = vec4(q, 1.0); return vec4(dot(u_view_rows[0], p), dot(u_view_rows[1], p), dot(u_view_rows[2], p), dot(u_view_rows[3], p)); }
vec4 light(vec3 q) { vec4 p = vec4(q, 1.0); return vec4(dot(u_view_rows[4], p), dot(u_view_rows[5], p), dot(u_view_rows[6], p), dot(u_view_rows[7], p)); }
vec3 lit(vec3 p) { vec4 s = light(p); return vec3(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5, s.z); }
uniform vec4 u_bones[192];
vec3 one(vec4 p, uint b) { return vec3(dot(u_bones[b * 3u], p), dot(u_bones[b * 3u + 1u], p), dot(u_bones[b * 3u + 2u], p)); }
vec3 skin(vec4 p, uvec4 b, vec4 w) { return one(p, b.x) * w.x + one(p, b.y) * w.y + one(p, b.z) * w.z + one(p, b.w) * w.w; }
void main() {
  vec3 p = skin(vec4(a_position, 1.0), a_indices, a_weight);
  gl_Position = view(p); v_normal = skin(vec4(a_normal, 0.0), a_indices, a_weight); v_uv = a_texcoord0; v_shadow = lit(p); v_tint = vec3(1.0, 1.0, 1.0);
}
