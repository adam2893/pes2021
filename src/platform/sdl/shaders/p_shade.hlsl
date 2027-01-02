// Only the depth counts; what is cut out throws no shadow.
Texture2D<float4> base : register(t0, space2);
SamplerState base_s : register(s0, space2);
cbuffer Material : register(b0, space3) { float cut; };

void main(float2 uv : TEXCOORD0) {
  if (cut > 0 && base.Sample(base_s, uv).a < 0.4) discard;
}
