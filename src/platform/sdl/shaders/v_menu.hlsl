// A corner of a menu's triangle: stage pixels (1920 x 1080, y down) to the picture's -1..1.
struct In { float2 at : TEXCOORD0; float2 uv : TEXCOORD1; float4 colour : TEXCOORD2; };
struct Out { float4 colour : TEXCOORD0; float2 uv : TEXCOORD1; float4 at : SV_Position; };

Out main(In v) {
  Out o;
  o.at = float4(v.at.x / 960.0 - 1.0, 1.0 - v.at.y / 540.0, 0.0, 1.0);
  o.uv = v.uv;
  o.colour = v.colour;
  return o;
}
