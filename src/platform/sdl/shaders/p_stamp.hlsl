Texture2D<float4> piece : register(t0, space2);     SamplerState piece_s : register(s0, space2);
float4 main(float2 uv : TEXCOORD0) : SV_Target0 { return piece.Sample(piece_s, uv); }
