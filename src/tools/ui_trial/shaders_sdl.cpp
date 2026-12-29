// Stage UI-2, trial (UI-R1): runs the original's translated pixel shaders (or, for a list with inputs of corners, its vertex shaders) through SDL's GPU API with the input of shader_case.h.
// usage: shaders_sdl <cases.txt> <folder: <name>.metal, or <name>.frag.spv and <name>.vert.spv> <results> [--driver name]
#include <SDL3/SDL.h>

#include <cstring>
#include <map>

#include "shader_case.h"

using namespace pes::ui::trial;

namespace {
[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }
template <class T> T* need(T* p, const char* what) { if (!p) fail(what); return p; }
constexpr uint32_t kUniforms = 4;    // SDL's limit for one stage; what is left over goes in as storage buffers
constexpr auto kFormat = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 4) return 2;
    const std::string dir = std::string(argv[2]) + "/";
    if (!SDL_Init(SDL_INIT_VIDEO)) fail("SDL_Init");
    SDL_GPUDevice* gpu = need(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV, false, argc > 5 ? argv[5] : nullptr), "device");
    const bool metal = SDL_GetGPUShaderFormats(gpu) & SDL_GPU_SHADERFORMAT_MSL;
    const auto upload_buffer = [&](const void* data, size_t n) {
      const SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(n), 0};
      SDL_GPUTransferBuffer* tb = need(SDL_CreateGPUTransferBuffer(gpu, &bi), "upload buffer");
      std::memcpy(need(SDL_MapGPUTransferBuffer(gpu, tb, false), "map"), data, n);
      SDL_UnmapGPUTransferBuffer(gpu, tb);
      return tb;
    };
    SDL_GPUTexture* target[8];
    SDL_GPUTextureCreateInfo ti{}; ti.format = kFormat; ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER; ti.width = ti.height = kSide; ti.layer_count_or_depth = ti.num_levels = 1;
    for (auto& t : target) t = need(SDL_CreateGPUTexture(gpu, &ti), "target");
    SDL_GPUSamplerCreateInfo si{}; si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR; si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT; si.max_lod = 1000;
    SDL_GPUSampler* sampler = need(SDL_CreateGPUSampler(gpu, &si), "sampler");
    si.enable_compare = true; si.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    SDL_GPUSampler* comparing = need(SDL_CreateGPUSampler(gpu, &si), "comparing sampler");
    constexpr uint32_t kPicture = kSide * kSide * 16;
    const SDL_GPUTransferBufferCreateInfo di{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, kPicture * 8, 0};
    SDL_GPUTransferBuffer* down = need(SDL_CreateGPUTransferBuffer(gpu, &di), "download buffer");
    std::map<std::string, SDL_GPUTexture*> made;   // by slot and kind
    const auto texture = [&](const Texture& t) {
      SDL_GPUTexture*& out = made[std::to_string(t.slot) + t.kind];
      if (out) return out;
      SDL_GPUTextureCreateInfo i = ti;
      i.format = is_depth(t) ? SDL_GPU_TEXTUREFORMAT_D32_FLOAT : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM; i.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER; i.layer_count_or_depth = layers(t.kind) * depth(t.kind);
      i.type = t.kind == "cube" ? SDL_GPU_TEXTURETYPE_CUBE : t.kind == "3d" ? SDL_GPU_TEXTURETYPE_3D : layers(t.kind) > 1 ? SDL_GPU_TEXTURETYPE_2D_ARRAY : SDL_GPU_TEXTURETYPE_2D;
      out = need(SDL_CreateGPUTexture(gpu, &i), "texture");
      const auto colours = texture_data(t);
      const auto depths = depth_data(t);
      SDL_GPUTransferBuffer* tb = is_depth(t) ? upload_buffer(depths.data(), depths.size() * 4) : upload_buffer(colours.data(), colours.size());
      SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(gpu), "commands");
      SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
      for (uint32_t k = 0; k < layers(t.kind); ++k) {
        const SDL_GPUTextureTransferInfo src{tb, k * kSide * kSide * 4, 0, 0};
        SDL_GPUTextureRegion dst{}; dst.texture = out; dst.layer = k; dst.w = dst.h = kSide; dst.d = depth(t.kind);
        SDL_UploadToGPUTexture(pass, &src, &dst, false);
      }
      SDL_EndGPUCopyPass(pass);
      SDL_SubmitGPUCommandBuffer(cmd);
      SDL_ReleaseGPUTransferBuffer(gpu, tb);
      return out;
    };
    Results results(argv[3]);
    size_t ran = 0, refused = 0, over = 0;
    for (const Case& c : read_cases(argv[1])) {
      SDL_GPUShader *vs = nullptr, *fs = nullptr;
      SDL_GPUGraphicsPipeline* pipe = nullptr;
      try {
        const uint32_t pairs = uint32_t(std::max(c.textures.size(), c.samplers.size())), uniforms = std::min(uint32_t(c.buffers.size()), kUniforms), left = uint32_t(c.buffers.size()) - uniforms, storage = left + uint32_t(c.rows.size());
        const bool corners = !c.outputs.empty();   // the vertex shader is the original's
        over += left > 0;
        std::string code[2];
        if (metal) code[0] = code[1] = read_file(dir + c.name + ".metal");
        else code[0] = read_file(dir + c.name + ".vert.spv"), code[1] = read_file(dir + c.name + ".frag.spv");
        for (int k = 0; k < 2; ++k) {
          SDL_GPUShaderCreateInfo i{};
          i.code = reinterpret_cast<const Uint8*>(code[k].data()); i.code_size = code[k].size();
          i.format = metal ? SDL_GPU_SHADERFORMAT_MSL : SDL_GPU_SHADERFORMAT_SPIRV;
          i.entrypoint = !metal ? "main" : corners ? k ? "seen" : "main0" : k ? "main0" : "vs";
          i.stage = k ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
          if (corners == !k) i.num_samplers = pairs, i.num_uniform_buffers = uniforms, i.num_storage_buffers = storage;
          (k ? fs : vs) = need(SDL_CreateGPUShader(gpu, &i), k ? "pixel shader" : "vertex shader");
        }
        SDL_GPUColorTargetDescription td[8]{};
        SDL_GPUColorTargetInfo ct[8]{};
        for (uint32_t i = 0; i < c.targets; ++i) {
          td[i].format = kFormat;
          ct[i].texture = target[i]; ct[i].clear_color = {kNothing, kNothing, kNothing, kNothing}; ct[i].load_op = SDL_GPU_LOADOP_CLEAR; ct[i].store_op = SDL_GPU_STOREOP_STORE;
        }
        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = vs; pi.fragment_shader = fs; pi.primitive_type = corners ? SDL_GPU_PRIMITIVETYPE_POINTLIST : SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        std::vector<SDL_GPUVertexAttribute> va;
        for (const Input& i : c.inputs) va.push_back({i.place, 0, i.whole ? SDL_GPU_VERTEXELEMENTFORMAT_UINT4 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, uint32_t(va.size() * 16)});
        const SDL_GPUVertexBufferDescription vb{0, uint32_t(va.size() * 16), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
        if (!va.empty()) pi.vertex_input_state = {&vb, 1, va.data(), uint32_t(va.size())};
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_CLOCKWISE; pi.rasterizer_state.enable_depth_clip = true;
        pi.target_info.color_target_descriptions = td; pi.target_info.num_color_targets = c.targets;
        pipe = need(SDL_CreateGPUGraphicsPipeline(gpu, &pi), "pipeline");
        std::vector<SDL_GPUTextureSamplerBinding> bind;
        for (uint32_t i = 0; i < pairs; ++i) bind.push_back({texture(i < c.textures.size() ? c.textures[i] : Texture{0, "2d"}), i < c.samplers.size() && c.samplers[i].compares ? comparing : sampler});
        SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(gpu), "commands");
        std::vector<SDL_GPUBuffer*> extra;   // storage buffers, then the corners
        if (storage || !va.empty()) {
          SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
          const auto fill = [&](const void* from, size_t n, SDL_GPUBufferUsageFlags usage) {
            const SDL_GPUBufferCreateInfo bi{usage, uint32_t(n), 0};
            extra.push_back(need(SDL_CreateGPUBuffer(gpu, &bi), "storage buffer"));
            SDL_GPUTransferBuffer* tb = upload_buffer(from, n);
            const SDL_GPUTransferBufferLocation src{tb, 0};
            const SDL_GPUBufferRegion dst{extra.back(), 0, uint32_t(n)};
            SDL_UploadToGPUBuffer(pass, &src, &dst, false);
            SDL_ReleaseGPUTransferBuffer(gpu, tb);
          };
          for (uint32_t i = 0; i < left; ++i) { const auto data = buffer_data(c.buffers[uniforms + i]); fill(data.data(), data.size() * 4, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ); }
          for (const Rows& r : c.rows) { const auto data = rows_data(r); fill(data.data(), data.size(), SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ); }
          if (!va.empty()) { const auto data = corner_data(c); fill(data.data(), data.size() * 4, SDL_GPU_BUFFERUSAGE_VERTEX); }
          SDL_EndGPUCopyPass(pass);
        }
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, ct, c.targets, nullptr);
        SDL_BindGPUGraphicsPipeline(pass, pipe);
        if (pairs) (corners ? SDL_BindGPUVertexSamplers : SDL_BindGPUFragmentSamplers)(pass, 0, bind.data(), pairs);
        if (storage) (corners ? SDL_BindGPUVertexStorageBuffers : SDL_BindGPUFragmentStorageBuffers)(pass, 0, extra.data(), storage);
        if (!va.empty()) { const SDL_GPUBufferBinding from{extra.back(), 0}; SDL_BindGPUVertexBuffers(pass, 0, &from, 1); }
        for (uint32_t i = 0; i < uniforms; ++i) { const auto data = buffer_data(c.buffers[i]); (corners ? SDL_PushGPUVertexUniformData : SDL_PushGPUFragmentUniformData)(cmd, i, data.data(), uint32_t(data.size() * 4)); }
        SDL_DrawGPUPrimitives(pass, corners ? kSide * kSide : 3, 1, 0, 0);
        SDL_EndGPURenderPass(pass);
        SDL_GPUCopyPass* copy = SDL_BeginGPUCopyPass(cmd);
        for (uint32_t i = 0; i < c.targets; ++i) {
          SDL_GPUTextureRegion src{}; src.texture = target[i]; src.w = src.h = kSide; src.d = 1;
          const SDL_GPUTextureTransferInfo dst{down, i * kPicture, 0, 0};
          SDL_DownloadFromGPUTexture(copy, &src, &dst);
        }
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence* fence = need(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd), "submit");
        SDL_WaitForGPUFences(gpu, true, &fence, 1);
        SDL_ReleaseGPUFence(gpu, fence);
        std::vector<float> out(size_t(kPicture / 4) * c.targets);
        std::memcpy(out.data(), need(SDL_MapGPUTransferBuffer(gpu, down, false), "map"), out.size() * 4);
        SDL_UnmapGPUTransferBuffer(gpu, down);
        for (auto* b : extra) SDL_ReleaseGPUBuffer(gpu, b);
        results.put(c.name, c.targets, out);
        ++ran;
      } catch (const std::exception& e) { results.put(c.name, 0, {}); if (++refused <= 5) std::printf("%s: %.300s\n", c.name.c_str(), e.what()); }
      if (pipe) SDL_ReleaseGPUGraphicsPipeline(gpu, pipe);
      if (vs) SDL_ReleaseGPUShader(gpu, vs);
      if (fs) SDL_ReleaseGPUShader(gpu, fs);
    }
    std::printf("SDL GPU, %s: %zu shaders ran, %zu refused; %zu have more constant buffers than SDL's four\n", SDL_GetGPUDeviceDriver(gpu), ran, refused, over);
    std::fflush(stdout);
    SDL_Quit();
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "shaders_sdl: %s\n", e.what()); return 1; }
}
