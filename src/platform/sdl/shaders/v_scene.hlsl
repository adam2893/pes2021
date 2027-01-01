// A corner of a model (engine/scene/scene.h): bent by up to four bones, then seen by the camera and by the light that throws the shadows.
struct In {
  float3 at : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float2 uv : TEXCOORD3; float4 weight : TEXCOORD4; uint4 bone : TEXCOORD5;
};
struct Out {
  float3 place : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float2 uv : TEXCOORD3; float3 shadow : TEXCOORD4; float4 at : SV_Position;
};
StructuredBuffer<float4> bones : register(t0, space0);   // three rows for each bone of each instance
cbuffer Frame : register(b0, space1) { float4 view[4], light[4]; };
cbuffer Which : register(b1, space1) { uint first; };      // row of the instance's first bone

float3 bent(float4 p, In v) {
  float3 sum = 0;
  for (int i = 0; i < 4; ++i) {
    const uint row = first + v.bone[i] * 3;
    sum += v.weight[i] * float3(dot(bones[row], p), dot(bones[row + 1], p), dot(bones[row + 2], p));
  }
  return sum;
}
float4 seen(float4 m[4], float3 p) { const float4 q = float4(p, 1); return float4(dot(m[0], q), dot(m[1], q), dot(m[2], q), dot(m[3], q)); }

Out main(In v) {
  Out o;
  o.place = bent(float4(v.at, 1), v);
  o.normal = bent(float4(v.normal, 0), v);
  o.tangent = float4(bent(float4(v.tangent.xyz, 0), v), v.tangent.w);
  o.uv = v.uv;
  const float4 s = seen(light, o.place);
  o.shadow = float3(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5, s.z);
  o.at = seen(view, o.place);
  return o;
}
