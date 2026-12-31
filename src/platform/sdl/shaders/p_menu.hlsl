// The colour rule of every draw in the original's menus (engine/ui/draw_list.h): picture x corner colour x mul + add.
Texture2D<float4> picture : register(t0, space2);
SamplerState smooth : register(s0, space2);
cbuffer Rule : register(b0, space3) { float4 mul; float4 add; };

float4 main(float4 colour : TEXCOORD0, float2 uv : TEXCOORD1) : SV_Target0 { return picture.Sample(smooth, uv) * colour * mul + add; }
