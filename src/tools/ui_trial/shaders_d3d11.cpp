// Stage UI-2, trial (UI-R1): runs the original's own pixel shaders, untouched, in Direct3D 11: the reference for the translated ones.
// usage: shaders_d3d11 <cases.txt> <folder: <name>.dxbc and <name>.vs.hlsl> <results> [--warp] [--keep: writes <name>.vs.dxbc]
#include <d3d11.h>
#include <d3dcompiler.h>
#include <windows.h>

#include <cstring>

#include "shader_case.h"

using namespace pes::ui::trial;

namespace {
void need(HRESULT r, const char* what) { if (FAILED(r)) { char m[96]; std::snprintf(m, sizeof m, "%s: %08lx", what, static_cast<unsigned long>(r)); throw std::runtime_error(m); } }
template <class T> struct Held {   // releases a COM object
  T* p = nullptr;
  Held() = default;
  Held(const Held&) = delete;
  Held(Held&& o) noexcept : p(o.p) { o.p = nullptr; }
  ~Held() { if (p) p->Release(); }
};
}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 4) return 2;
    bool warp = false, keep = false;
    for (int i = 4; i < argc; ++i) { if (!std::strcmp(argv[i], "--warp")) warp = true; if (!std::strcmp(argv[i], "--keep")) keep = true; }
    const std::string dir = std::string(argv[2]) + "/";
    Held<ID3D11Device> dev; Held<ID3D11DeviceContext> ctx;
    need(D3D11CreateDevice(nullptr, warp ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0, D3D11_SDK_VERSION, &dev.p, nullptr, &ctx.p), "device");
    Results results(argv[3]);
    D3D11_TEXTURE2D_DESC td{}; td.Width = td.Height = kSide; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R32G32B32A32_FLOAT; td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_RENDER_TARGET;
    Held<ID3D11Texture2D> target[8], back; Held<ID3D11RenderTargetView> view[8];
    for (int i = 0; i < 8; ++i) { need(dev.p->CreateTexture2D(&td, nullptr, &target[i].p), "target"); need(dev.p->CreateRenderTargetView(target[i].p, nullptr, &view[i].p), "view"); }
    td.BindFlags = 0; td.Usage = D3D11_USAGE_STAGING; td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    need(dev.p->CreateTexture2D(&td, nullptr, &back.p), "copy");
    D3D11_SAMPLER_DESC sd{}; sd.Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT; sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP; sd.MaxLOD = D3D11_FLOAT32_MAX; sd.ComparisonFunc = D3D11_COMPARISON_NEVER;
    Held<ID3D11SamplerState> sampler, comparing; need(dev.p->CreateSamplerState(&sd, &sampler.p), "sampler");
    sd.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT; sd.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    need(dev.p->CreateSamplerState(&sd, &comparing.p), "comparing sampler");
    D3D11_RASTERIZER_DESC rd{}; rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
    Held<ID3D11RasterizerState> raster; need(dev.p->CreateRasterizerState(&rd, &raster.p), "raster state");
    const D3D11_VIEWPORT vp{0, 0, float(kSide), float(kSide), 0, 1};
    size_t ran = 0, refused = 0;
    for (const Case& c : read_cases(argv[1])) try {
      const std::string code = read_file(dir + c.name + ".dxbc"), text = read_file(dir + c.name + ".vs.hlsl");
      Held<ID3DBlob> blob, errors;
      if (FAILED(D3DCompile(text.data(), text.size(), nullptr, nullptr, nullptr, "main", "vs_5_0", 0, 0, &blob.p, &errors.p))) throw std::runtime_error(errors.p ? static_cast<const char*>(errors.p->GetBufferPointer()) : "vertex shader");
      if (keep) std::ofstream(dir + c.name + ".vs.dxbc", std::ios::binary).write(static_cast<const char*>(blob.p->GetBufferPointer()), std::streamsize(blob.p->GetBufferSize()));
      Held<ID3D11VertexShader> vs; Held<ID3D11PixelShader> ps;
      need(dev.p->CreateVertexShader(blob.p->GetBufferPointer(), blob.p->GetBufferSize(), nullptr, &vs.p), "vertex shader");
      need(dev.p->CreatePixelShader(code.data(), code.size(), nullptr, &ps.p), "pixel shader");
      ctx.p->ClearState();
      std::vector<Held<ID3D11Buffer>> buffers(c.buffers.size());
      for (size_t i = 0; i < c.buffers.size(); ++i) {
        const auto data = buffer_data(c.buffers[i]);
        const D3D11_BUFFER_DESC bd{UINT(data.size() * 4), D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0};
        const D3D11_SUBRESOURCE_DATA init{data.data(), 0, 0};
        need(dev.p->CreateBuffer(&bd, &init, &buffers[i].p), "buffer");
        ctx.p->PSSetConstantBuffers(c.buffers[i].slot, 1, &buffers[i].p);
      }
      std::vector<Held<ID3D11ShaderResourceView>> views(c.textures.size());
      for (size_t i = 0; i < c.textures.size(); ++i) {
        const Texture& t = c.textures[i];
        const auto colours = texture_data(t);
        const auto depths = depth_data(t);
        const auto* data = is_depth(t) ? reinterpret_cast<const uint8_t*>(depths.data()) : colours.data();   // four bytes for each place in both
        D3D11_SUBRESOURCE_DATA init[6];
        for (int k = 0; k < 6; ++k) init[k] = {data + (k < int(layers(t.kind)) ? k : 0) * kSide * kSide * 4, kSide * 4, kSide * kSide * 4};
        Held<ID3D11Resource> r;
        if (t.kind == "3d") {
          const D3D11_TEXTURE3D_DESC d{kSide, kSide, kSide, 1, DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0, 0};
          need(dev.p->CreateTexture3D(&d, init, reinterpret_cast<ID3D11Texture3D**>(&r.p)), "texture");
        } else {
          D3D11_TEXTURE2D_DESC d{}; d.Width = d.Height = kSide; d.MipLevels = 1; d.ArraySize = layers(t.kind); d.Format = is_depth(t) ? DXGI_FORMAT_R32_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM; d.SampleDesc.Count = 1; d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
          d.MiscFlags = t.kind == "cube" ? UINT(D3D11_RESOURCE_MISC_TEXTURECUBE) : 0;
          need(dev.p->CreateTexture2D(&d, init, reinterpret_cast<ID3D11Texture2D**>(&r.p)), "texture");
        }
        need(dev.p->CreateShaderResourceView(r.p, nullptr, &views[i].p), "texture view");
        ctx.p->PSSetShaderResources(t.slot, 1, &views[i].p);
      }
      for (const Sampler& s : c.samplers) ctx.p->PSSetSamplers(s.slot, 1, s.compares ? &comparing.p : &sampler.p);
      ID3D11RenderTargetView* to[8];
      const float nothing[] = {kNothing, kNothing, kNothing, kNothing};
      for (uint32_t i = 0; i < c.targets; ++i) to[i] = view[i].p, ctx.p->ClearRenderTargetView(view[i].p, nothing);
      ctx.p->OMSetRenderTargets(c.targets, to, nullptr);
      ctx.p->RSSetState(raster.p); ctx.p->RSSetViewports(1, &vp);
      ctx.p->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
      ctx.p->VSSetShader(vs.p, nullptr, 0); ctx.p->PSSetShader(ps.p, nullptr, 0);
      ctx.p->Draw(3, 0);
      std::vector<float> out;
      for (uint32_t i = 0; i < c.targets; ++i) {
        ctx.p->CopyResource(back.p, target[i].p);
        D3D11_MAPPED_SUBRESOURCE m; need(ctx.p->Map(back.p, 0, D3D11_MAP_READ, 0, &m), "read back");
        for (uint32_t y = 0; y < kSide; ++y) { const float* row = reinterpret_cast<const float*>(static_cast<const char*>(m.pData) + y * m.RowPitch); out.insert(out.end(), row, row + kSide * 4); }
        ctx.p->Unmap(back.p, 0);
      }
      results.put(c.name, c.targets, out);
      ++ran;
    } catch (const std::exception& e) { results.put(c.name, 0, {}); if (++refused <= 5) std::printf("%s: %s\n", c.name.c_str(), e.what()); }
    std::printf("Direct3D 11%s: %zu shaders ran, %zu refused\n", warp ? " (WARP)" : "", ran, refused);
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "shaders_d3d11: %s\n", e.what()); return 1; }
}
