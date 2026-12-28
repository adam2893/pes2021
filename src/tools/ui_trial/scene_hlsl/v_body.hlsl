struct Out { float3 normal : TEXCOORD0; float2 uv : TEXCOORD1; float3 shadow : TEXCOORD2; float3 tint : TEXCOORD3; float4 at : SV_Position; };
cbuffer Block : register(b0, space1) { float4 view[4], light[4], bones[192]; };
float4 turn(float4 m[4], float4 p) { return float4(dot(m[0], p), dot(m[1], p), dot(m[2], p), dot(m[3], p)); }
float3 lit(float3 p) { float4 s = turn(light, float4(p, 1)); return float3(s.x * 0.5 + 0.5, 0.5 - s.y * 0.5, s.z); }
float3 skin(float4 p, uint4 b, float4 w) {
  float3 o = 0;
  for (int i = 0; i < 4; ++i) o += w[i] * float3(dot(bones[b[i] * 3], p), dot(bones[b[i] * 3 + 1], p), dot(bones[b[i] * 3 + 2], p));
  return o;
}
Out main(float3 at : TEXCOORD0, float3 normal : TEXCOORD1, float2 uv : TEXCOORD2, uint4 bone : TEXCOORD3, float4 weight : TEXCOORD4) {
  Out o;
  float3 p = skin(float4(at, 1), bone, weight);
  o.at = turn(view, float4(p, 1)); o.normal = skin(float4(normal, 0), bone, weight); o.uv = uv; o.shadow = lit(p); o.tint = 1;
  return o;
}
