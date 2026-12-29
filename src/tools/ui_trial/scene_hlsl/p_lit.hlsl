Texture2D picture : register(t0, space2); SamplerState wrap : register(s0, space2);
Texture2D<float> shade : register(t1, space2); SamplerComparisonState nearer : register(s1, space2);
struct In { float3 normal : TEXCOORD0; float2 uv : TEXCOORD1; float3 shadow : TEXCOORD2; float3 tint : TEXCOORD3; };
struct Out { float4 colour : SV_Target0, normal : SV_Target1; };
Out main(In i) {
  float light = 0;
  for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) light += shade.SampleCmpLevelZero(nearer, i.shadow.xy + float2(x, y) / 2048, i.shadow.z - 0.002) / 9;
  float3 n = normalize(i.normal);
  Out o;
  o.colour = float4(picture.Sample(wrap, i.uv).rgb * i.tint * (0.35 + 1.4 * light * saturate(dot(n, normalize(float3(-20, 40, -15))))), 1);
  o.normal = float4(n * 0.5 + 0.5, 1);
  return o;
}
