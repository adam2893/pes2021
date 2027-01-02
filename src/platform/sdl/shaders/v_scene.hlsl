// A corner of a model whose material has no shader of the original, and of every model in the picture of the shadows. It reads the same blocks as the original's
// own vertex shaders (docs/formats/shaders.md), so that the renderer fills them once.
struct In {
  float3 at : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float2 uv : TEXCOORD3; float4 weight : TEXCOORD4; uint4 bone : TEXCOORD5;
};
struct Out {
  float2 uv : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float3 now : TEXCOORD3; float3 before : TEXCOORD4; float4 at : SV_Position;
};
cbuffer Scene : register(b0, space1) { float4 seen[4], projection[4], view[4], world_before[4], seen_before[4]; };
cbuffer Object : register(b1, space1) { float4 view_world[4], world[4], weights; };   // weights.x: 0 for what does not bend
cbuffer Bones : register(b2, space1) { float4 bones[192]; };                          // three rows each: 32 now, 32 as they were in the picture before

float4 by(float4 m[4], float4 p) { return float4(dot(m[0], p), dot(m[1], p), dot(m[2], p), dot(m[3], p)); }
float3 bent(float4 p, In v, uint first) {
  float3 sum = 0;
  for (int i = 0; i < 4; ++i) {
    const uint row = first + v.bone[i] * 3;
    sum += v.weight[i] * float3(dot(bones[row], p), dot(bones[row + 1], p), dot(bones[row + 2], p));
  }
  return sum;
}
float3 to_eye(float3 direction) { return float3(dot(view[0].xyz, direction), dot(view[1].xyz, direction), dot(view[2].xyz, direction)); }

Out main(In v) {
  Out o;
  const bool bends = weights.x != 0;
  const float4 p = float4(v.at, 1), n = float4(v.normal, 0), t = float4(v.tangent.xyz, 0);
  const float4 now = float4(bends ? bent(p, v, 0) : by(world, p).xyz, 1), before = float4(bends ? bent(p, v, 96) : by(world_before, p).xyz, 1);
  o.at = by(seen, now);
  o.now = o.at.xyw;
  o.before = by(seen_before, before).xyw;
  o.normal = to_eye(bends ? bent(n, v, 0) : by(world, n).xyz);
  o.tangent = float4(to_eye(bends ? bent(t, v, 0) : by(world, t).xyz), v.tangent.w);
  o.uv = v.uv;
  return o;
}
