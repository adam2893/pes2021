// One piece of what is printed on clothes (engine/scene/scene.h, Stamp): four corners, as two triangles.
cbuffer Piece : register(b0, space1) { float4 corners[4]; };   // where in the picture that is made, and where in the other
struct Out { float2 uv : TEXCOORD0; float4 at : SV_Position; };
Out main(uint n : SV_VertexID) {
  const float4 c = corners[n];
  Out o;
  o.uv = c.zw;
  o.at = float4(c.x * 2 - 1, 1 - c.y * 2, 0, 1);
  return o;
}
