// The same corner as in v_scene.hlsl, seen by the light only.
struct In {
  float3 at : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float2 uv : TEXCOORD3; float4 weight : TEXCOORD4; uint4 bone : TEXCOORD5;
};
StructuredBuffer<float4> bones : register(t0, space0);
cbuffer Frame : register(b0, space1) { float4 view[4], light[4]; };
cbuffer Which : register(b1, space1) { uint first; };
struct Out { float2 uv : TEXCOORD0; float4 at : SV_Position; };

Out main(In v) {
  float3 sum = 0;
  for (int i = 0; i < 4; ++i) {
    const uint row = first + v.bone[i] * 3;
    const float4 p = float4(v.at, 1);
    sum += v.weight[i] * float3(dot(bones[row], p), dot(bones[row + 1], p), dot(bones[row + 2], p));
  }
  const float4 q = float4(sum, 1);
  Out o;
  o.uv = v.uv;
  o.at = float4(dot(light[0], q), dot(light[1], q), dot(light[2], q), dot(light[3], q));
  return o;
}
