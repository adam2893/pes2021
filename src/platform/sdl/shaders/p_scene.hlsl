// What a material without a shader of the original (placeholder PH-G1) puts into the five pictures, in the same form as the original's shaders do.
Texture2D<float4> base : register(t0, space2);      SamplerState base_s : register(s0, space2);
Texture2D<float4> normals : register(t1, space2);   SamplerState normals_s : register(s1, space2);
Texture2D<float4> gloss : register(t2, space2);     SamplerState gloss_s : register(s2, space2);
cbuffer System : register(b0, space3) { float4 param, info, size; };       // param.w: how much opacity counts as something; size: of the picture
cbuffer Material : register(b1, space3) { float4 tint, has; };             // has: a normal map, a gloss map
struct In { float2 uv : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float3 now : TEXCOORD3; float3 before : TEXCOORD4; bool front : SV_IsFrontFace; };
struct Out { float4 colour : SV_Target0, normal : SV_Target1, matter : SV_Target2; float2 moved : SV_Target3; float4 own : SV_Target4; };

Out main(In i) {
  Out o;
  const float4 c = base.Sample(base_s, i.uv);
  if (c.a < param.w * 0.5) discard;
  float3 n = normalize(i.normal) * (i.front ? 1 : -1);
  if (has.x > 0) {
    const float4 m = normals.Sample(normals_s, i.uv);
    const float2 xy = float2(m.a * m.r, m.g) * 2 - 1;
    const float3 t = normalize(i.tangent.xyz - n * dot(n, i.tangent.xyz)), b = cross(n, t) * i.tangent.w;
    n = normalize(t * xy.x + b * xy.y + n * sqrt(saturate(1 - dot(xy, xy))));
  }
  // The direction on an octahedron, eleven bits for each of the two numbers: ten in one channel each, the lowest of both in the opacity.
  const float2 q = n.xy / (abs(n.x) + abs(n.y) + abs(n.z)), turned = (q >= 0 ? 1 : -1) * (1 - abs(q.yx));
  const uint2 whole = uint2(((n.z < 0 ? q : turned) * 0.5 + 0.5) * 2047);
  o.normal = float4((whole >> 1) / 1023.0, 0, ((whole.x & 1) * 2 + (whole.y & 1)) / 3.0);
  const float2 g = has.y > 0 ? gloss.Sample(gloss_s, i.uv).xy : float2(0.2, 0.7);
  o.colour = float4(c.rgb * tint.rgb, 1);
  o.matter = float4(g.y, g.x, 0, 0);
  o.moved = (i.now.xy / i.now.z - i.before.xy / i.before.z) * float2(0.5, -0.5) * size.xy;
  o.own = 0;
  return o;
}
