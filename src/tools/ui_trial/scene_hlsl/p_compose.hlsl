Texture2D scene : register(t0, space2); Texture2D normals : register(t1, space2); Texture2D glow : register(t2, space2); SamplerState a : register(s0, space2); SamplerState b : register(s1, space2); SamplerState d : register(s2, space2);
float4 main(float2 uv : TEXCOORD0) : SV_Target {
  float3 c = scene.Sample(a, uv).rgb * (0.8 + 0.2 * normals.Sample(b, uv).y) + glow.Sample(d, uv).rgb * 0.7;
  return float4(pow(c / (1 + c), 1 / 2.2), 1);
}
