// What one can look through, when its shader of the original cannot be used yet (placeholder PH-G1): its colour, lit from everywhere alike or shining by itself.
Texture2D<float4> base : register(t0, space2);      SamplerState base_s : register(s0, space2);
cbuffer System : register(b0, space3) { float4 param; };
cbuffer Material : register(b1, space3) { float4 tint, light; };
float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
  const float4 c = base.Sample(base_s, uv);
  const float a = c.a * tint.a;
  return float4(pow(max(c.rgb * tint.rgb, 1e-5), 2.2) * light.rgb * a, a);
}
