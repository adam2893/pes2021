// Placeholder PH-G2: one sun and a plain sky over the five pictures, until the original's lights are read (stage G7).
Texture2D<float> shade : register(t0, space2);      SamplerComparisonState shade_s : register(s0, space2);  // first: the only sampler that is used
Texture2D<float4> colours : register(t1, space2);
Texture2D<float4> normals : register(t2, space2);
Texture2D<float4> matters : register(t3, space2);
Texture2D<float4> own : register(t4, space2);
Texture2D<float> depths : register(t5, space2);
cbuffer Frame : register(b0, space3) {
  float4 view[3], eye, lens;              // lens: 1 / across, 1 / up, and the two numbers that make a distance of a depth
  float4 seen_by_sun[3], to_sun, sun, sky, ground;  // eye.w: size of a point of the shadow picture; to_sun.w, sun.w: the whole picture against the part that is drawn on
};

float4 main(float2 uv : TEXCOORD0, float4 at : SV_Position) : SV_Target0 {
  const int3 here = int3(at.xy, 0);
  const float depth = depths.Load(here);
  if (depth <= 0) return float4(sky.rgb * 0.5, 1);
  const float far = lens.z / (depth - lens.w);
  const float3 p = float3((uv.x * to_sun.w * 2 - 1) * lens.x, (1 - uv.y * sun.w * 2) * lens.y, 1) * far;
  const float3 place = eye.xyz + view[0].xyz * p.x + view[1].xyz * p.y + view[2].xyz * p.z;

  const float4 packed = normals.Load(here), c = colours.Load(here), matter = matters.Load(here);
  const uint low = uint(packed.a * 3 + 0.5);
  const float2 q = (uint2(packed.xy * 1023 + 0.5) * 2 + uint2(low >> 1, low & 1)) / 2047.0 * 2 - 1;
  const float z = abs(q.x) + abs(q.y) - 1;
  const float3 n = normalize(float3(z < 0 ? q : (q >= 0 ? 1 : -1) * (1 - abs(q.yx)), z));

  float lit = 0;
  const float4 w = float4(place, 1);
  const float3 s = float3(dot(seen_by_sun[0], w) * 0.5 + 0.5, 0.5 - dot(seen_by_sun[1], w) * 0.5, dot(seen_by_sun[2], w));
  for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) lit += shade.SampleCmpLevelZero(shade_s, s.xy + float2(x, y) * eye.w, s.z - 0.0015) / 9;
  if (any(s.xy < 0) || any(s.xy > 1)) lit = 1;

  const float3 l = float3(dot(view[0].xyz, to_sun.xyz), dot(view[1].xyz, to_sun.xyz), dot(view[2].xyz, to_sun.xyz)), e = normalize(-p), h = normalize(l + e);
  const float3 colour = c.rgb <= 0.04045 ? c.rgb / 12.92 : pow(abs(c.rgb + 0.055) / 1.055, 2.4);
  const float facing = saturate(dot(n, l)), nh = saturate(dot(n, h)), nv = saturate(dot(n, e)) + 0.05, rough = max(matter.x, 0.15), a = rough * rough, d = nh * nh * (a * a - 1) + 1;
  const float mirror = 0.08 * matter.y + (1 - 0.08 * matter.y) * pow(1 - saturate(dot(e, h)), 5) * (1 - rough);
  const float shine = mirror * a * a / (3.14159 * d * d) / (4 * max(nv * (1 - a) + a, 0.1));
  const float up = n.x * view[0].y + n.y * view[1].y + n.z * view[2].y;
  const float3 around = lerp(ground.rgb, sky.rgb, up * 0.5 + 0.5);
  return float4(colour * (facing * sun.rgb * lit + around) + shine * facing * sun.rgb * lit + own.Load(here).rgb, 1);
}
