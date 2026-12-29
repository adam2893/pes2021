Texture2D picture : register(t0, space2); SamplerState clamped : register(s0, space2);
float4 main(float2 uv : TEXCOORD0) : SV_Target { return float4(max(picture.Sample(clamped, uv).rgb - 0.6, 0), 1); }
