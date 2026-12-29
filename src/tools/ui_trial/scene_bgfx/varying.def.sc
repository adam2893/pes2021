vec3 v_normal : TEXCOORD0 = vec3(0.0, 0.0, 0.0);
vec2 v_uv : TEXCOORD1 = vec2(0.0, 0.0);
vec3 v_shadow : TEXCOORD2 = vec3(0.0, 0.0, 0.0);
vec3 v_tint : TEXCOORD3 = vec3(0.0, 0.0, 0.0);

vec3 a_position : POSITION;
vec3 a_normal : NORMAL;
vec2 a_texcoord0 : TEXCOORD0;
uvec4 a_indices : BLENDINDICES;
vec4 a_weight : BLENDWEIGHT;
vec4 i_data0 : TEXCOORD31;
vec4 i_data1 : TEXCOORD30;
