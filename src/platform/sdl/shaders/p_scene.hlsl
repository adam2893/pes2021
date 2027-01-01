// Placeholder PH-G1: one shader of our own for every material of the original, until the original's are read. Linear light, metres.
Texture2D<float4> base : register(t0, space2);      SamplerState base_s : register(s0, space2);
Texture2D<float4> normals : register(t1, space2);   SamplerState normals_s : register(s1, space2);
Texture2D<float4> gloss : register(t2, space2);     SamplerState gloss_s : register(s2, space2);
Texture2D<float4> grain : register(t3, space2);     SamplerState grain_s : register(s3, space2);
Texture2D<float> shade : register(t4, space2);      SamplerComparisonState shade_s : register(s4, space2);
Texture2D<float4> print : register(t5, space2);     SamplerState print_s : register(s5, space2);
cbuffer Frame : register(b0, space3) { float4 eye, to_sun, sun, sky, ground; };   // eye.w: size of a point of the shadow picture
// repeat; kind (scene.h); cut: 1 cuts out by opacity, 2 lays over. packed: where a normal map has its two parts, 0 none, 1 red and green, 2 opacity and green.
cbuffer Material : register(b1, space3) { float2 repeat; float kind, cut, packed, has_gloss, has_grain, printed; float4 back, name, chest, tint; };
// printed: 1 a shirt, 2 shorts (scene.h, Marking). The sums are those of the original's shaders for the two (p_d8b93d05, p_5df44e89): a name lies over the number of the back, the
// small badge over the one of the chest, and what is printed covers the cloth by the square of its opacity.
static const float kSkin = 1, kCloth = 2, kHair = 3, kTurf = 4, kGlow = 5;

float4 piece(float2 at, float2 from, float2 size) { return print.SampleBias(print_s, from + saturate(at) * size, -1); }
bool inside(float2 at) { return all(at >= 0) && all(at <= 1); }
float3 with_print(float3 cloth, float2 uv) {
  const float2 on_chest = uv * chest.xy + chest.zw, on_back = uv * back.xy + back.zw, on_name = uv * name.xy + name.zw;
  if (printed == 2) { const float4 n = print.Sample(print_s, saturate(on_chest)); return lerp(cloth, n.rgb, n.a); }
  const float4 number = piece(on_back, float2(0.64, 0), float2(0.24, 1)), letters = piece(on_name, 0, float2(0.64, 1)), small = piece(on_chest, float2(0.88, 0), float2(0.12, 0.5));
  const float a_name = inside(on_name) ? letters.a : 0, a_number = inside(on_back) ? (1 - a_name) * number.a : 0;
  const float covered = small.a * small.a + a_number * a_number + a_name * a_name;
  return lerp(cloth, small.rgb * small.a + number.rgb * a_number + letters.rgb * a_name, covered);
}

struct In {
  float3 place : TEXCOORD0; float3 normal : TEXCOORD1; float4 tangent : TEXCOORD2; float2 uv : TEXCOORD3; float3 shadow : TEXCOORD4; bool front : SV_IsFrontFace;
};

float4 main(In i) : SV_Target0 {
  float4 colour = base.Sample(base_s, i.uv * repeat);
  colour.rgb *= tint.rgb;
  if (printed > 0) colour.rgb = with_print(colour.rgb, i.uv);
  float opacity = 1;
  if (cut == 1) {
    opacity = saturate((colour.a - 0.4) / max(fwidth(colour.a), 0.001) + 0.5);
    if (opacity <= 0) discard;
  } else if (cut == 2) opacity = colour.a;

  if (kind == kGlow) return float4(colour.rgb, opacity);

  float3 n = normalize(i.normal) * (i.front ? 1 : -1);
  if (packed > 0) {
    const float4 m = normals.Sample(normals_s, i.uv * repeat);
    const float2 xy = (packed == 1 ? m.rg : m.ag) * 2 - 1;
    const float3 t = normalize(i.tangent.xyz - n * dot(n, i.tangent.xyz)), b = cross(n, t) * i.tangent.w;
    n = normalize(t * xy.x + b * xy.y + n * sqrt(saturate(1 - dot(xy, xy))));
  }
  const float3 to_eye = normalize(eye.xyz - i.place), half_way = normalize(to_eye + to_sun.xyz);

  float rough = kind == kSkin ? 0.5 : kind == kHair ? 0.45 : kind == kCloth ? 0.75 : kind == kTurf ? 0.9 : 0.45;
  if (has_gloss > 0) rough = clamp(gloss.Sample(gloss_s, i.uv).g, 0.2, 1);
  if (has_grain > 0) {   // grass that lies away from the eye shows its bright side
    const float2 lean = grain.Sample(grain_s, i.uv).rg * 2 - 1;
    colour.rgb *= 1 - 0.22 * dot(lean, normalize(to_eye.xz + 1e-4));
  }

  float lit = 0;
  for (int y = -1; y <= 1; ++y) for (int x = -1; x <= 1; ++x) lit += shade.SampleCmpLevelZero(shade_s, i.shadow.xy + float2(x, y) * eye.w, i.shadow.z - 0.0015) / 9;
  if (any(i.shadow.xy < 0) || any(i.shadow.xy > 1)) lit = 1;

  const float facing = dot(n, to_sun.xyz);
  const float3 soft = kind == kSkin ? saturate((facing + float3(0.3, 0.12, 0.06)) / float3(1.3, 1.12, 1.06)) : saturate(facing);   // light goes a little way through skin
  const float nh = saturate(dot(n, half_way)), nv = saturate(dot(n, to_eye)) + 0.05, a = rough * rough, d = nh * nh * (a * a - 1) + 1;
  const float mirror = 0.04 + 0.96 * pow(1 - saturate(dot(to_eye, half_way)), 5);
  const float shine = mirror * a * a / (3.14159 * d * d) / (4 * max(nv * (1 - a) + a, 0.1)) * (kind == kTurf ? 0.2 : 1);
  const float3 around = lerp(ground.rgb, sky.rgb, n.y * 0.5 + 0.5);
  return float4(colour.rgb * (soft * sun.rgb * lit + around) + shine * saturate(facing) * sun.rgb * lit, opacity);
}
