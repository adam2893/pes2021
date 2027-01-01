// One direction of the original's blur (engine/ui/blur.h): the picture's own point and five to each side, `step` apart by the listed distances.
Texture2D<float4> picture : register(t0, space2);
SamplerState smooth : register(s0, space2);
cbuffer Rule : register(b0, space3) { float4 step; };

static const float2 kTaps[5] = {{1.5, 0.120731}, {3.5, 0.111658}, {5.5, 0.097010}, {7.5, 0.079177}, {9.5, 0.060707}};

float4 main(float4 colour : TEXCOORD0, float2 uv : TEXCOORD1) : SV_Target0 {
  float4 sum = picture.Sample(smooth, uv) * 0.061436;
  [unroll] for (int i = 0; i < 5; ++i) sum += (picture.Sample(smooth, uv + step.xy * kTaps[i].x) + picture.Sample(smooth, uv - step.xy * kTaps[i].x)) * kTaps[i].y;
  return sum;
}
