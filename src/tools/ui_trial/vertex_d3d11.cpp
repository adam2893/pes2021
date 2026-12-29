// Stage UI-2, trial (UI-R1): runs the original's own vertex shaders, untouched, in Direct3D 11 and keeps what they give for 1,024 made-up corners.
// usage: vertex_d3d11 <cases.txt> <folder with <name>.dxbc> <results> [--warp]
#include <d3d11.h>
#include <windows.h>

#include "shader_case.h"

using namespace pes::ui::trial;

namespace {
void need(HRESULT r, const char* what) { if (FAILED(r)) { char m[96]; std::snprintf(m, sizeof m, "%s: %08lx", what, static_cast<unsigned long>(r)); throw std::runtime_error(m); } }
}  // namespace

int main(int argc, char** argv) {   // a trial that ends at once: what it made is given back by the system
  try {
    if (argc < 4) return 2;
    ID3D11Device* dev; ID3D11DeviceContext* ctx;
    need(D3D11CreateDevice(nullptr, argc > 4 ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx), "device");
    D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; sd.MaxLOD = D3D11_FLOAT32_MAX; sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    ID3D11SamplerState* sampler; need(dev->CreateSamplerState(&sd, &sampler), "sampler");
    const auto buffer = [&](const void* data, size_t n, UINT bind, UINT stride = 0) {
      const D3D11_BUFFER_DESC bd{UINT(n), D3D11_USAGE_DEFAULT, bind, 0, stride ? UINT(D3D11_RESOURCE_MISC_BUFFER_STRUCTURED) : 0, stride};
      const D3D11_SUBRESOURCE_DATA init{data, 0, 0};
      ID3D11Buffer* b; need(dev->CreateBuffer(&bd, data ? &init : nullptr, &b), "buffer");
      return b;
    };
    Results results(argv[3]);
    size_t ran = 0, refused = 0;
    for (const Case& c : read_cases(argv[1])) try {
      const std::string code = read_file(std::string(argv[2]) + "/" + c.name + ".dxbc");
      ctx->ClearState();
      std::vector<D3D11_SO_DECLARATION_ENTRY> seen;
      UINT stride = 0;
      for (const Output& o : c.outputs) if (o.picture < 8) seen.push_back({0, o.name.c_str(), o.index, 0, BYTE(o.count), 0}), stride += o.count * 4;
      ID3D11VertexShader* vs; ID3D11GeometryShader* gs;
      need(dev->CreateVertexShader(code.data(), code.size(), nullptr, &vs), "vertex shader");
      need(dev->CreateGeometryShaderWithStreamOutput(code.data(), code.size(), seen.data(), UINT(seen.size()), &stride, 1, D3D11_SO_NO_RASTERIZED_STREAM, nullptr, &gs), "stream output");
      if (!c.inputs.empty()) {
        std::vector<D3D11_INPUT_ELEMENT_DESC> in;
        for (const Input& i : c.inputs) in.push_back({i.name.c_str(), i.index, i.whole ? DXGI_FORMAT_R32G32B32A32_UINT : DXGI_FORMAT_R32G32B32A32_FLOAT, 0, UINT(in.size() * 16), D3D11_INPUT_PER_VERTEX_DATA, 0});
        ID3D11InputLayout* layout; need(dev->CreateInputLayout(in.data(), UINT(in.size()), code.data(), code.size(), &layout), "input layout");
        const auto data = corner_data(c);
        ID3D11Buffer* vb = buffer(data.data(), data.size() * 4, D3D11_BIND_VERTEX_BUFFER);
        const UINT step = UINT(c.inputs.size() * 16), zero = 0;
        ctx->IASetVertexBuffers(0, 1, &vb, &step, &zero);
        ctx->IASetInputLayout(layout);
      }
      for (const Buffer& b : c.buffers) { const auto data = buffer_data(b); ID3D11Buffer* cb = buffer(data.data(), data.size() * 4, D3D11_BIND_CONSTANT_BUFFER); ctx->VSSetConstantBuffers(b.slot, 1, &cb); }
      for (const Rows& r : c.rows) {
        const auto data = rows_data(r);
        ID3D11ShaderResourceView* v; need(dev->CreateShaderResourceView(buffer(data.data(), data.size(), D3D11_BIND_SHADER_RESOURCE, r.stride), nullptr, &v), "rows");
        ctx->VSSetShaderResources(r.slot, 1, &v);
      }
      for (const Texture& t : c.textures) {
        const auto data = texture_data(t);
        const D3D11_SUBRESOURCE_DATA init{data.data(), kSide * 4, 0};
        D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = kSide; d.MipLevels = d.ArraySize = 1; d.Format = DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ID3D11Texture2D* x; need(dev->CreateTexture2D(&d, &init, &x), "texture");
        ID3D11ShaderResourceView* v; need(dev->CreateShaderResourceView(x, nullptr, &v), "texture view");
        ctx->VSSetShaderResources(t.slot, 1, &v);
      }
      for (const Sampler& s : c.samplers) ctx->VSSetSamplers(s.slot, 1, &sampler);
      ID3D11Buffer* to = buffer(nullptr, size_t(stride) * kSide * kSide, D3D11_BIND_STREAM_OUTPUT);
      const UINT zero = 0;
      ctx->SOSetTargets(1, &to, &zero);
      ctx->VSSetShader(vs, nullptr, 0); ctx->GSSetShader(gs, nullptr, 0);
      ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
      ctx->Draw(kSide * kSide, 0);
      const D3D11_BUFFER_DESC bd{stride * kSide * kSide, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0, 0};
      ID3D11Buffer* back; need(dev->CreateBuffer(&bd, nullptr, &back), "copy");
      ctx->CopyResource(back, to);
      D3D11_MAPPED_SUBRESOURCE m; need(ctx->Map(back, 0, D3D11_MAP_READ, 0, &m), "read back");
      const float* from = static_cast<const float*>(m.pData);
      std::vector<float> out(size_t(kSide * kSide * 4) * c.targets);
      for (uint32_t v = 0; v < kSide * kSide; ++v)
        for (const Output& o : c.outputs)
          if (o.picture < 8) for (uint32_t k = 0; k < o.count; ++k) out[(size_t(o.picture) * kSide * kSide + v) * 4 + o.first + k] = *from++;
      ctx->Unmap(back, 0);
      results.put(c.name, c.targets, out);
      ++ran;
    } catch (const std::exception& e) { results.put(c.name, 0, {}); if (++refused <= 5) std::printf("%s: %s\n", c.name.c_str(), e.what()); }
    std::printf("Direct3D 11%s: %zu vertex shaders ran, %zu refused\n", argc > 4 ? " (WARP)" : "", ran, refused);
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "vertex_d3d11: %s\n", e.what()); return 1; }
}
