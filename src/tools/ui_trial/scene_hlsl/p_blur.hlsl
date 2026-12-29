Texture2D picture : register(t0, space2); SamplerState clamped : register(s0, space2);
cbuffer Rule : register(b0, space3) { float4 rule; };
float4 main(float2 uv : TEXCOORD0) : SV_Target {
  static const float w[5] = {0.227027, 0.194594, 0.121622, 0.054054, 0.016216};
  float3 c = picture.Sample(clamped, uv).rgb * w[0];
  for (int i = 1; i < 5; ++i) c += (picture.Sample(clamped, uv + rule.xy * i).rgb + picture.Sample(clamped, uv - rule.xy * i).rgb) * w[i];
  return float4(c, 1);
}
