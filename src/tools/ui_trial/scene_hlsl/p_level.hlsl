Texture2D picture : register(t0, space2); SamplerState wrap : register(s0, space2);
cbuffer Rule : register(b0, space3) { float4 rule; };
float4 main(float2 uv : TEXCOORD0) : SV_Target { return picture.SampleLevel(wrap, uv * rule.xy, rule.z); }
