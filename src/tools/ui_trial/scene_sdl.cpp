// Stage UI-2, trial (UI-R1): the made-up 3D load of scene.h through SDL's GPU API.
// usage: scene_sdl <textures.put> <folder with shaders> <out: picture.rgba> <out: levels.res> [pictures] [driver] [cycle: spare copies of the targets, so that a picture need not wait for the one before]
#include <SDL3/SDL.h>

#include <map>

#include "scene.h"

using namespace pes::ui::trial;

namespace {

[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }
template <class T> T* need(T* p, const char* what) { if (!p) fail(what); return p; }

constexpr auto kHdr = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, k8 = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, kFull = SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT;
constexpr auto kDepth = SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT, kShade = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
constexpr auto kDrawn = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;

SDL_GPUTextureFormat format(uint32_t k) {
  switch (k) {
    case 0: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
    case 2: return SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM;
    case 4: return SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM;
    case 6: return SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM;
    case 8: return SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM;
  }
  throw std::runtime_error("format " + std::to_string(k));
}

struct Trial {
  SDL_GPUDevice* gpu;
  std::string dir;
  std::map<std::string, SDL_GPUGraphicsPipeline*> pipes;
  SDL_GPUBuffer *corners, *places, *stand;
  SDL_GPUTexture *shade, *depth, *hdr, *normals, *half[2], *final;
  SDL_GPUSampler *wrap, *clamped, *nearer, *exact;
  std::vector<SDL_GPUTexture*> textures;
  bool cycle = false;

  SDL_GPUShader* shader(const std::string& name, uint32_t samplers, uint32_t uniforms) {
    const SDL_GPUShaderFormat has = SDL_GetGPUShaderFormats(gpu);
    SDL_GPUShaderCreateInfo i{};
    i.format = has & SDL_GPU_SHADERFORMAT_MSL ? SDL_GPU_SHADERFORMAT_MSL : has & SDL_GPU_SHADERFORMAT_SPIRV ? SDL_GPU_SHADERFORMAT_SPIRV : SDL_GPU_SHADERFORMAT_DXBC;
    i.entrypoint = i.format == SDL_GPU_SHADERFORMAT_MSL ? "main0" : "main";
    const std::string code = file(dir + "/" + name + (i.format == SDL_GPU_SHADERFORMAT_MSL ? ".metal" : i.format == SDL_GPU_SHADERFORMAT_SPIRV ? ".spv" : ".dxbc"));
    i.code = reinterpret_cast<const Uint8*>(code.data()); i.code_size = code.size();
    i.stage = name[0] == 'v' ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    i.num_samplers = samplers; i.num_uniform_buffers = uniforms;
    return need(SDL_CreateGPUShader(gpu, &i), name.c_str());
  }

  struct Kind { const char *vertex, *pixel; uint32_t samplers, uniforms; std::vector<SDL_GPUTextureFormat> targets; SDL_GPUTextureFormat depth = SDL_GPU_TEXTUREFORMAT_INVALID; bool writes = false, only_marked = false; };
  void pipe(const std::string& name, const Kind& k) {
    const bool full = std::string(k.vertex) == "v_full", crowd = std::string(k.vertex) == "v_crowd";
    const SDL_GPUVertexBufferDescription vb[] = {{0, sizeof(Corner), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0}, {1, sizeof(Instance), SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0}};
    const SDL_GPUVertexAttribute va[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 12}, {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 24}, {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, 32},
                                         {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 36}, {5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0}, {6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 16}};
    SDL_GPUGraphicsPipelineCreateInfo i{};
    i.vertex_shader = shader(k.vertex, 0, full ? 0 : 1); i.fragment_shader = shader(k.pixel, k.samplers, k.uniforms);
    if (!full) i.vertex_input_state = {vb, crowd ? 2u : 1u, va, crowd ? 7u : 5u};
    i.rasterizer_state.enable_depth_clip = true;
    SDL_GPUColorTargetDescription td[2]{};
    for (size_t t = 0; t < k.targets.size(); ++t) {
      td[t].format = k.targets[t];
      if (k.only_marked) td[t].blend_state = {SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDOP_ADD, Uint8(t ? 0 : 15), true, true, 0, 0};
    }
    auto& d = i.depth_stencil_state;
    d.enable_depth_test = d.enable_depth_write = k.depth != SDL_GPU_TEXTUREFORMAT_INVALID && !k.only_marked;
    d.compare_op = SDL_GPU_COMPAREOP_LESS;
    d.enable_stencil_test = k.writes || k.only_marked;
    d.compare_mask = d.write_mask = 0xFF;
    d.front_stencil_state = {SDL_GPU_STENCILOP_KEEP, k.writes ? SDL_GPU_STENCILOP_REPLACE : SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP, k.writes ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_EQUAL};
    d.back_stencil_state = d.front_stencil_state;
    i.target_info = {td, Uint32(k.targets.size()), k.depth, k.depth != SDL_GPU_TEXTUREFORMAT_INVALID, 0, 0, 0};
    pipes[name] = need(SDL_CreateGPUGraphicsPipeline(gpu, &i), name.c_str());
    SDL_ReleaseGPUShader(gpu, i.vertex_shader); SDL_ReleaseGPUShader(gpu, i.fragment_shader);
  }

  SDL_GPUTexture* texture(SDL_GPUTextureFormat f, SDL_GPUTextureUsageFlags usage, uint32_t w, uint32_t h, uint32_t levels = 1) {
    SDL_GPUTextureCreateInfo i{};
    i.format = f; i.usage = usage; i.width = w; i.height = h; i.layer_count_or_depth = 1; i.num_levels = levels;
    return need(SDL_CreateGPUTexture(gpu, &i), "texture");
  }

  SDL_GPUTransferBuffer* carry(const void* data, size_t n) {
    const SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(n), 0};
    SDL_GPUTransferBuffer* tb = need(SDL_CreateGPUTransferBuffer(gpu, &bi), "upload buffer");
    std::memcpy(need(SDL_MapGPUTransferBuffer(gpu, tb, false), "map"), data, n);
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    return tb;
  }

  void load(const Scene& s, const std::vector<Packed>& packed) {
    pipe("shadow", {"v_shadow", "p_none", 0, 0, {}, kShade});
    pipe("body", {"v_body", "p_lit", 2, 0, {kHdr, k8}, kDepth, true});
    pipe("field", {"v_body", "p_lit", 2, 0, {kHdr, k8}, kDepth});
    pipe("crowd", {"v_crowd", "p_lit", 2, 0, {kHdr, k8}, kDepth});
    pipe("tint", {"v_full", "p_tint", 0, 0, {kHdr, k8}, kDepth, false, true});
    pipe("bright", {"v_full", "p_bright", 1, 0, {kHdr}});
    pipe("blur", {"v_full", "p_blur", 1, 1, {kHdr}});
    pipe("compose", {"v_full", "p_compose", 3, 0, {k8}});
    pipe("level", {"v_full", "p_level", 1, 1, {kFull}});
    shade = texture(kShade, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, kShadow, kShadow);
    depth = texture(kDepth, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, kWide, kHigh);
    hdr = texture(kHdr, kDrawn, kWide, kHigh); normals = texture(k8, kDrawn, kWide, kHigh); final = texture(k8, kDrawn, kWide, kHigh);
    for (auto& h : half) h = texture(kHdr, kDrawn, kWide / 2, kHigh / 2);
    SDL_GPUSamplerCreateInfo si{};
    si.max_lod = 1000;
    exact = need(SDL_CreateGPUSampler(gpu, &si), "sampler");
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR; si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    wrap = need(SDL_CreateGPUSampler(gpu, &si), "sampler");
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    clamped = need(SDL_CreateGPUSampler(gpu, &si), "sampler");
    si.enable_compare = true; si.compare_op = SDL_GPU_COMPAREOP_LESS;
    nearer = need(SDL_CreateGPUSampler(gpu, &si), "sampler");
    SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(gpu), "commands");
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    const auto buffer = [&](const void* data, size_t n, SDL_GPUBufferUsageFlags usage) {
      const SDL_GPUBufferCreateInfo bi{usage, uint32_t(n), 0};
      SDL_GPUBuffer* b = need(SDL_CreateGPUBuffer(gpu, &bi), "buffer");
      SDL_GPUTransferBuffer* tb = carry(data, n);
      const SDL_GPUTransferBufferLocation src{tb, 0};
      const SDL_GPUBufferRegion dst{b, 0, uint32_t(n)};
      SDL_UploadToGPUBuffer(pass, &src, &dst, false);
      SDL_ReleaseGPUTransferBuffer(gpu, tb);
      return b;
    };
    corners = buffer(s.corners.data(), s.corners.size() * sizeof(Corner), SDL_GPU_BUFFERUSAGE_VERTEX);
    places = buffer(s.places.data(), s.places.size() * 4, SDL_GPU_BUFFERUSAGE_INDEX);
    stand = buffer(s.stand.data(), s.stand.size() * sizeof(Instance), SDL_GPU_BUFFERUSAGE_VERTEX);
    const bool blocks = !std::strcmp(SDL_GetGPUDeviceDriver(gpu), "direct3d12");   // SDL 3.4.22 hands Direct3D 12 the size as it is, which refuses levels under a block of 4x4; the others want the true size
    for (const Packed& p : packed) {
      textures.push_back(texture(format(p.format), SDL_GPU_TEXTUREUSAGE_SAMPLER, p.width, p.height, uint32_t(p.levels.size())));
      for (uint32_t l = 0; l < p.levels.size(); ++l) {
        SDL_GPUTransferBuffer* tb = carry(p.levels[l].data(), p.levels[l].size());
        const SDL_GPUTextureTransferInfo src{tb, 0, 0, 0};
        SDL_GPUTextureRegion dst{}; dst.texture = textures.back(); dst.mip_level = l; dst.w = std::max(1u, p.width >> l); dst.h = std::max(1u, p.height >> l); dst.d = 1;
        if (blocks && p.format) dst.w = (dst.w + 3) & ~3u, dst.h = (dst.h + 3) & ~3u;
        SDL_UploadToGPUTexture(pass, &src, &dst, false);
        SDL_ReleaseGPUTransferBuffer(gpu, tb);
      }
    }
    SDL_EndGPUCopyPass(pass);
    if (!SDL_SubmitGPUCommandBuffer(cmd)) fail("upload");
  }

  SDL_GPURenderPass* begin(SDL_GPUCommandBuffer* cmd, std::initializer_list<SDL_GPUTexture*> to, SDL_GPUTexture* z = nullptr) {
    SDL_GPUColorTargetInfo ct[2]{};
    uint32_t n = 0;
    for (SDL_GPUTexture* t : to) ct[n].texture = t, ct[n].load_op = SDL_GPU_LOADOP_CLEAR, ct[n].cycle = cycle, ct[n++].store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo st{};
    st.texture = z; st.clear_depth = 1; st.load_op = st.stencil_load_op = SDL_GPU_LOADOP_CLEAR; st.cycle = cycle;
    st.store_op = z == shade ? SDL_GPU_STOREOP_STORE : SDL_GPU_STOREOP_DONT_CARE; st.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    return SDL_BeginGPURenderPass(cmd, ct, n, z ? &st : nullptr);
  }

  void full(SDL_GPURenderPass* pass, const char* name, std::vector<SDL_GPUTextureSamplerBinding> from) {
    SDL_BindGPUGraphicsPipeline(pass, pipes[name]);
    if (!from.empty()) SDL_BindGPUFragmentSamplers(pass, 0, from.data(), uint32_t(from.size()));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
  }

  void draw(SDL_GPUCommandBuffer* cmd, const Scene& s, float time) {
    std::array<Block, kBodies> blocks;
    for (uint32_t i = 0; i < kBodies; ++i) blocks[i] = Scene::block(int(i), time);
    const Block still = Scene::block(-1, 0);
    const SDL_GPUBufferBinding vb[] = {{corners, 0}, {stand, 0}}, ib{places, 0};
    const auto bodies = [&](SDL_GPURenderPass* pass) {
      for (const Block& b : blocks) { SDL_PushGPUVertexUniformData(cmd, 0, &b, sizeof b); SDL_DrawGPUIndexedPrimitives(pass, s.body.count, 1, s.body.first, 0, 0); }
    };
    SDL_GPURenderPass* pass = begin(cmd, {}, shade);
    SDL_BindGPUVertexBuffers(pass, 0, vb, 1); SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    SDL_BindGPUGraphicsPipeline(pass, pipes["shadow"]);
    bodies(pass);
    SDL_EndGPURenderPass(pass);
    pass = begin(cmd, {hdr, normals}, depth);
    SDL_BindGPUVertexBuffers(pass, 0, vb, 1); SDL_BindGPUIndexBuffer(pass, &ib, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    const auto part = [&](const char* name, SDL_GPUTexture* t) {
      SDL_BindGPUGraphicsPipeline(pass, pipes[name]);
      const SDL_GPUTextureSamplerBinding from[] = {{t, wrap}, {shade, nearer}};
      SDL_BindGPUFragmentSamplers(pass, 0, from, 2);
    };
    part("body", textures[0]); SDL_SetGPUStencilReference(pass, 1);
    bodies(pass);
    SDL_PushGPUVertexUniformData(cmd, 0, &still, sizeof still);
    part("field", textures[8]);
    SDL_DrawGPUIndexedPrimitives(pass, s.field.count, 1, s.field.first, 0, 0);
    part("crowd", textures[6]);
    SDL_BindGPUVertexBuffers(pass, 1, vb + 1, 1);   // only now: SDL 3.4.22 on Direct3D 12 keeps the row width of the pipeline before (corrected in SDL's main branch)
    SDL_DrawGPUIndexedPrimitives(pass, s.box.count, kStand, s.box.first, 0, 0);
    full(pass, "tint", {});
    SDL_EndGPURenderPass(pass);
    pass = begin(cmd, {half[0]}); full(pass, "bright", {{hdr, clamped}}); SDL_EndGPURenderPass(pass);
    for (int k = 0; k < 2; ++k) {
      const float rule[4] = {k ? 0 : 2.f / kWide, k ? 2.f / kHigh : 0, 0, 0};
      SDL_PushGPUFragmentUniformData(cmd, 0, rule, sizeof rule);
      pass = begin(cmd, {half[1 - k]}); full(pass, "blur", {{half[k], clamped}}); SDL_EndGPURenderPass(pass);
    }
    pass = begin(cmd, {final}); full(pass, "compose", {{hdr, clamped}, {normals, clamped}, {half[0], clamped}}); SDL_EndGPURenderPass(pass);
  }

  std::vector<uint8_t> back(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* t, uint32_t w, uint32_t h, uint32_t size) {
    const SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, w * h * size, 0};
    SDL_GPUTransferBuffer* tb = need(SDL_CreateGPUTransferBuffer(gpu, &bi), "download buffer");
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{}; src.texture = t; src.w = w; src.h = h; src.d = 1;
    const SDL_GPUTextureTransferInfo dst{tb, 0, 0, 0};
    SDL_DownloadFromGPUTexture(pass, &src, &dst);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence* fence = need(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd), "submit");
    SDL_WaitForGPUFences(gpu, true, &fence, 1);
    SDL_ReleaseGPUFence(gpu, fence);
    std::vector<uint8_t> out(w * h * size);
    std::memcpy(out.data(), need(SDL_MapGPUTransferBuffer(gpu, tb, false), "map"), out.size());
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    SDL_ReleaseGPUTransferBuffer(gpu, tb);
    return out;
  }
};

}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 5) return 2;
    const auto packed = read_packed(argv[1]);
    const Scene s;
    const int pictures = argc > 5 ? std::stoi(argv[5]) : 600;
    if (!SDL_Init(SDL_INIT_VIDEO)) fail("SDL_Init");
    const auto empty = memory();
    const double begin = now();
    Trial t{};
    t.gpu = need(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC, false, argc > 6 && *argv[6] ? argv[6] : nullptr), "device");
    t.dir = argv[2];
    t.cycle = argc > 7;
    t.load(s, packed);
    SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(t.gpu), "commands");
    t.draw(cmd, s, 0.4f);
    const auto picture = t.back(cmd, t.final, kWide, kHigh, 4);
    const double start = now() - begin;
    save(argv[3], picture.data(), picture.size());
    std::ofstream levels(argv[4], std::ios::binary);
    SDL_GPUTexture* target = t.texture(kFull, kDrawn, kLevel, kLevel);
    for (size_t i = 0; i < packed.size(); ++i)
      for (const uint32_t level : {0u, 3u}) {
        if (level >= packed[i].levels.size()) continue;
        cmd = need(SDL_AcquireGPUCommandBuffer(t.gpu), "commands");
        const float rule[4] = {float(kLevel) / float(packed[i].width >> level), float(kLevel) / float(packed[i].height >> level), float(level), 0};
        SDL_PushGPUFragmentUniformData(cmd, 0, rule, sizeof rule);
        SDL_GPURenderPass* pass = t.begin(cmd, {target});
        t.full(pass, "level", {{t.textures[i], t.exact}});
        SDL_EndGPURenderPass(pass);
        const auto got = t.back(cmd, target, kLevel, kLevel, 16);
        char name[40]{};
        std::snprintf(name, sizeof name, "format%u_%zu_level%u", packed[i].format, i, level);
        const uint32_t n = 64;
        levels.write(name, 40).write(reinterpret_cast<const char*>(&n), 4).write(reinterpret_cast<const char*>(got.data()), std::streamsize(got.size()));
      }
    const double from = now(), work = worked();
    SDL_GPUFence* waiting[2] = {};   // at most two pictures under way
    for (int i = 0; i < pictures; ++i) {
      SDL_GPUFence*& f = waiting[i % 2];
      if (f) SDL_WaitForGPUFences(t.gpu, true, &f, 1), SDL_ReleaseGPUFence(t.gpu, f);
      cmd = need(SDL_AcquireGPUCommandBuffer(t.gpu), "commands");
      t.draw(cmd, s, float(i) / 60);
      f = need(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd), "submit");
    }
    SDL_WaitForGPUIdle(t.gpu);
    if (pictures) report((std::string("SDL GPU, ") + SDL_GetGPUDeviceDriver(t.gpu) + (t.cycle ? ", spare targets" : "")).c_str(), start, now() - from, worked() - work, pictures, empty, memory());
    std::fflush(stdout);
    SDL_Quit();
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "scene_sdl: %s\n", e.what()); return 1; }
}
