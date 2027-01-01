// From light to what a screen shows (part of placeholder PH-G2): bright parts run out softly (curve of K. Narkowicz, 2015, a fit to ACES), then the sRGB curve.
Texture2D<float4> light : register(t0, space2);
SamplerState light_s : register(s0, space2);
cbuffer Rule : register(b0, space3) { float exposure; };

float4 main(float2 uv : TEXCOORD0) : SV_Target0 {
  const float3 c = light.Sample(light_s, uv).rgb * exposure, m = saturate(c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14));
  return float4(m <= 0.0031308 ? m * 12.92 : 1.055 * pow(max(m, 1e-5), 1 / 2.4) - 0.055, 1);
}
