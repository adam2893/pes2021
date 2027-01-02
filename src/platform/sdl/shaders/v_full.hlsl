// One triangle over the whole picture.
struct Out { float2 uv : TEXCOORD0; float4 at : SV_Position; };
Out main(uint i : SV_VertexID) { Out o; o.uv = float2((i << 1) & 2, i & 2); o.at = float4(o.uv.x * 2 - 1, 1 - o.uv.y * 2, 0, 1); return o; }
