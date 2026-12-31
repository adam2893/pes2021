// Stage UI-2, trial of SDL's GPU API: draws a menu's list (ui_screen --list) into a picture, compares it with the software drawer and measures the time.
// A trial for the choice of the renderer (UI-R1), not part of the game.   usage: ui_trial_sdl <list.pul> [--frames N] [--window] [--free] [--driver name] [--shaders dir]
//   [--original: the original's own menu pixel shader, translated on this machine: the .metal file, elsewhere a folder with ui.vert and ui.frag as .spv or .dxbc]
#include <SDL3/SDL.h>

#include <cstring>
#include <fstream>
#include <iterator>
#include <unordered_map>

#include "list_file.h"
#include "measure.h"

using namespace pes::ui;
using namespace pes::ui::trial;

namespace {

constexpr char kMsl[] = R"(
#include <metal_stdlib>
using namespace metal;
struct In { float2 at [[attribute(0)]]; float2 uv [[attribute(1)]]; float4 colour [[attribute(2)]]; };
struct Out { float4 at [[position]]; float2 uv; float4 colour; };
struct Rule { float4 mul, add; };
vertex Out vs(In v [[stage_in]]) { return {float4(v.at.x / 960 - 1, 1 - v.at.y / 540, 0, 1), v.uv, v.colour}; }
fragment float4 fs(Out v [[stage_in]], constant Rule& r [[buffer(0)]], texture2d<float> t [[texture(0)]], sampler s [[sampler(0)]]) {
  return t.sample(s, v.uv) * v.colour * r.mul + r.add;
}
)";

// Gives the original's pixel shader what the original's vertex shader gives it: place in the picture and least alpha, factor, addition, colour.
constexpr char kVertexForOriginal[] = R"(
#include <metal_stdlib>
using namespace metal;
struct In { float2 at [[attribute(0)]]; float2 uv [[attribute(1)]]; float4 colour [[attribute(2)]]; };
struct Out { float4 at [[position]]; float3 uv [[user(locn0)]]; float4 mul [[user(locn1)]]; float4 add [[user(locn2)]]; float4 colour [[user(locn3)]]; };
struct Rule { float4 mul, add; };
vertex Out vs(In v [[stage_in]], constant Rule& r [[buffer(0)]]) { return {float4(v.at.x / 960 - 1, 1 - v.at.y / 540, 0, 1), float3(v.uv, 0), r.mul, r.add, v.colour}; }
)";

[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }
template <class T> T* need(T* p, const char* what) { if (!p) fail(what); return p; }

std::string read_all(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  return {std::istreambuf_iterator<char>(f), {}};
}

SDL_GPUShader* shader(SDL_GPUDevice* gpu, SDL_GPUShaderStage stage, const std::string& dir, const std::string& original) {
  const bool vertex = stage == SDL_GPU_SHADERSTAGE_VERTEX;
  const SDL_GPUShaderFormat has = SDL_GetGPUShaderFormats(gpu);
  SDL_GPUShaderCreateInfo i{};
  std::string code = kMsl;
  i.format = SDL_GPU_SHADERFORMAT_MSL;
  i.entrypoint = vertex ? "vs" : "fs";
  if (!(has & SDL_GPU_SHADERFORMAT_MSL)) {
    const bool spirv = has & SDL_GPU_SHADERFORMAT_SPIRV;
    i.format = spirv ? SDL_GPU_SHADERFORMAT_SPIRV : SDL_GPU_SHADERFORMAT_DXBC;
    i.entrypoint = "main";
    code = read_all((original.empty() ? dir : original) + (vertex ? "/ui.vert" : "/ui.frag") + (spirv ? ".spv" : ".dxbc"));
  } else if (!original.empty()) code = vertex ? kVertexForOriginal : read_all(original), i.entrypoint = vertex ? "vs" : "main0";
  i.code = reinterpret_cast<const Uint8*>(code.data());
  i.code_size = code.size();
  i.stage = stage;
  i.num_samplers = vertex ? 0 : 1;
  i.num_uniform_buffers = vertex == !original.empty() ? 1 : 0;
  return need(SDL_CreateGPUShader(gpu, &i), "shader");
}

struct Trial {
  SDL_GPUDevice* gpu = nullptr;
  SDL_GPUGraphicsPipeline* pipes[4] = {};   // by Mask; close = a full picture that empties the mask
  SDL_GPUTexture *colour = nullptr, *stencil = nullptr;
  SDL_GPUBuffer* vertices = nullptr;
  SDL_GPUSampler* sampler = nullptr;
  std::vector<SDL_GPUTexture*> textures;    // 0 = white
  struct Call { uint32_t first, count, texture; Mask mask; float rule[8]; };
  std::vector<Call> calls;
  bool rule_in_vertex = false;

  SDL_GPUTexture* texture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, uint32_t w, uint32_t h) {
    SDL_GPUTextureCreateInfo i{};
    i.format = format; i.usage = usage; i.width = w; i.height = h; i.layer_count_or_depth = 1; i.num_levels = 1;
    return need(SDL_CreateGPUTexture(gpu, &i), "texture");
  }

  void upload(SDL_GPUCopyPass* pass, const void* data, size_t n, SDL_GPUTexture* to, uint32_t w, uint32_t h) {
    const SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, uint32_t(n), 0};
    SDL_GPUTransferBuffer* tb = need(SDL_CreateGPUTransferBuffer(gpu, &bi), "upload buffer");
    std::memcpy(need(SDL_MapGPUTransferBuffer(gpu, tb, false), "map"), data, n);
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    if (to) {
      const SDL_GPUTextureTransferInfo src{tb, 0, 0, 0};
      SDL_GPUTextureRegion dst{}; dst.texture = to; dst.w = w; dst.h = h; dst.d = 1;
      SDL_UploadToGPUTexture(pass, &src, &dst, false);
    } else {
      const SDL_GPUTransferBufferLocation src{tb, 0};
      const SDL_GPUBufferRegion dst{vertices, 0, uint32_t(n)};
      SDL_UploadToGPUBuffer(pass, &src, &dst, false);
    }
    SDL_ReleaseGPUTransferBuffer(gpu, tb);
  }

  void build(const DrawList& list, const std::string& shaders, const std::string& original) {
    constexpr auto kStencil = SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT;
    colour = texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, kWidth, kHeight);
    stencil = texture(kStencil, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, kWidth, kHeight);
    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler = need(SDL_CreateGPUSampler(gpu, &si), "sampler");

    SDL_GPUShader *vs = shader(gpu, SDL_GPU_SHADERSTAGE_VERTEX, shaders, original), *fs = shader(gpu, SDL_GPU_SHADERSTAGE_FRAGMENT, shaders, original);
    rule_in_vertex = !original.empty();
    const SDL_GPUVertexBufferDescription vb{0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    const SDL_GPUVertexAttribute va[] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0}, {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 8}, {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 16}};
    for (int m = 0; m < 4; ++m) {
      SDL_GPUColorTargetDescription target{};
      target.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
      auto& b = target.blend_state;
      b.enable_blend = true;
      b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
      b.dst_color_blendfactor = b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
      b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
      b.color_blend_op = b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
      const bool writes_mask = Mask(m) == Mask::open || Mask(m) == Mask::close;
      b.enable_color_write_mask = writes_mask;   // with mask 0: no colour
      SDL_GPUGraphicsPipelineCreateInfo i{};
      i.vertex_shader = vs; i.fragment_shader = fs;
      i.vertex_input_state = {&vb, 1, va, 3};
      i.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
      i.rasterizer_state.enable_depth_clip = true;
      auto& d = i.depth_stencil_state;
      d.enable_stencil_test = Mask(m) != Mask::none;
      d.compare_mask = d.write_mask = 0xFF;
      d.front_stencil_state = {SDL_GPU_STENCILOP_KEEP, writes_mask ? SDL_GPU_STENCILOP_REPLACE : SDL_GPU_STENCILOP_KEEP, SDL_GPU_STENCILOP_KEEP,
                               writes_mask ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_EQUAL};
      d.back_stencil_state = d.front_stencil_state;
      i.target_info.color_target_descriptions = &target;
      i.target_info.num_color_targets = 1;
      i.target_info.depth_stencil_format = kStencil;
      i.target_info.has_depth_stencil_target = true;
      pipes[m] = need(SDL_CreateGPUGraphicsPipeline(gpu, &i), "pipeline");
    }
    SDL_ReleaseGPUShader(gpu, vs);
    SDL_ReleaseGPUShader(gpu, fs);

    std::vector<Vertex> all{{0, 0, 0, 0}, {2 * kWidth, 0, 0, 0}, {0, 2 * kHeight, 0, 0}};   // the full picture for `close`
    std::unordered_map<const Image*, uint32_t> at;
    std::vector<const Image*> images;
    for (const Draw& d : list) {
      Call c{0, 3, 0, d.mask, {}};
      if (d.mask != Mask::close) c.first = uint32_t(all.size()), c.count = uint32_t(d.vertices.size()), all.insert(all.end(), d.vertices.begin(), d.vertices.end());
      if (d.image) {
        const auto [it, added] = at.emplace(d.image.get(), uint32_t(images.size()) + 1);
        if (added) images.push_back(d.image.get());
        c.texture = it->second;
      }
      std::copy_n(d.mul, 4, c.rule); std::copy_n(d.add, 4, c.rule + 4);
      calls.push_back(c);
    }
    const SDL_GPUBufferCreateInfo bi{SDL_GPU_BUFFERUSAGE_VERTEX, uint32_t(all.size() * sizeof(Vertex)), 0};
    vertices = need(SDL_CreateGPUBuffer(gpu, &bi), "vertex buffer");
    SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(gpu), "commands");
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    upload(pass, all.data(), all.size() * sizeof(Vertex), nullptr, 0, 0);
    const uint32_t white = 0xFFFFFFFF;
    textures.push_back(texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, 1));
    upload(pass, &white, 4, textures[0], 1, 1);
    for (const Image* m : images) {
      textures.push_back(texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, uint32_t(m->width), uint32_t(m->height)));
      upload(pass, m->bytes.data(), m->bytes.size(), textures.back(), uint32_t(m->width), uint32_t(m->height));
    }
    SDL_EndGPUCopyPass(pass);
    if (!SDL_SubmitGPUCommandBuffer(cmd)) fail("upload");
  }

  void draw(SDL_GPUCommandBuffer* cmd) {
    SDL_GPUColorTargetInfo ct{};
    ct.texture = colour; ct.clear_color = {0, 0, 0, 1}; ct.load_op = SDL_GPU_LOADOP_CLEAR; ct.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo st{};
    st.texture = stencil; st.load_op = st.stencil_load_op = SDL_GPU_LOADOP_CLEAR; st.store_op = st.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, &st);
    const SDL_GPUBufferBinding vb{vertices, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vb, 1);
    for (const Call& c : calls) {
      SDL_BindGPUGraphicsPipeline(pass, pipes[int(c.mask)]);
      SDL_SetGPUStencilReference(pass, c.mask == Mask::close ? 0 : 1);
      const SDL_GPUTextureSamplerBinding tb{textures[c.texture], sampler};
      SDL_BindGPUFragmentSamplers(pass, 0, &tb, 1);
      (rule_in_vertex ? SDL_PushGPUVertexUniformData : SDL_PushGPUFragmentUniformData)(cmd, 0, c.rule, sizeof c.rule);
      if (c.count) SDL_DrawGPUPrimitives(pass, c.count, 1, c.first, 0);
    }
    SDL_EndGPURenderPass(pass);
  }

  void submit_and_wait(SDL_GPUCommandBuffer* cmd) {
    SDL_GPUFence* fence = need(SDL_SubmitGPUCommandBufferAndAcquireFence(cmd), "submit");
    SDL_WaitForGPUFences(gpu, true, &fence, 1);
    SDL_ReleaseGPUFence(gpu, fence);
  }

  std::vector<uint8_t> picture() {
    const SDL_GPUTransferBufferCreateInfo bi{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, kWidth * kHeight * 4, 0};
    SDL_GPUTransferBuffer* tb = need(SDL_CreateGPUTransferBuffer(gpu, &bi), "download buffer");
    SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(gpu), "commands");
    draw(cmd);
    SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{}; src.texture = colour; src.w = kWidth; src.h = kHeight; src.d = 1;
    const SDL_GPUTextureTransferInfo dst{tb, 0, 0, 0};
    SDL_DownloadFromGPUTexture(pass, &src, &dst);
    SDL_EndGPUCopyPass(pass);
    submit_and_wait(cmd);
    std::vector<uint8_t> out(kWidth * kHeight * 4);
    std::memcpy(out.data(), need(SDL_MapGPUTransferBuffer(gpu, tb, false), "map"), out.size());
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    SDL_ReleaseGPUTransferBuffer(gpu, tb);
    return out;
  }
};

}  // namespace

int main(int argc, char** argv) {
  try {
    std::string path, driver, original, shaders = ".";
    int frames = 300;
    bool in_window = false, waits = true;
    for (int i = 1; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--window") in_window = true;
      else if (a == "--free") waits = false;   // does not wait for the screen
      else if (a == "--frames" && i + 1 < argc) frames = std::stoi(argv[++i]);
      else if (a == "--driver" && i + 1 < argc) driver = argv[++i];
      else if (a == "--original" && i + 1 < argc) original = argv[++i];
      else if (a == "--shaders" && i + 1 < argc) shaders = argv[++i];
      else path = a;
    }
    if (path.empty()) { std::fprintf(stderr, "usage: ui_trial_sdl <list.pul> [--frames N] [--window] [--driver name] [--shaders dir]\n"); return 2; }
    if (!SDL_Init(SDL_INIT_VIDEO)) fail("SDL_Init");
    const DrawList list = read_list(path);
    Trial t;
    Times begin, one, shown;
    begin.start();
    t.gpu = need(SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC, false, driver.empty() ? nullptr : driver.c_str()), "device");
    t.build(list, shaders, original);
    const auto got = t.picture();
    begin.stop();
    std::printf("SDL %d, driver %s, %zu draws, %zu pictures\n", SDL_GetVersion(), SDL_GetGPUDeviceDriver(t.gpu), t.calls.size(), t.textures.size() - 1);
    compare(list, got, original.empty() ? "SDL GPU" : "SDL GPU with the original's shader", original.empty() ? 1 : 0.25f);
    begin.print("start, upload and first picture");
    for (int i = 0; i < frames; ++i) {
      one.start();
      SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(t.gpu), "commands");
      t.draw(cmd);
      t.submit_and_wait(cmd);
      one.stop();
    }
    one.print("one picture, drawn and finished by the graphics card");
    Times back;
    for (int i = 0; i < frames && !in_window; ++i) { back.start(); t.picture(); back.stop(); }   // what bgfx_trial can measure
    back.print("one picture, drawn, finished by the graphics card and read back");
    if (in_window) {
      SDL_Window* w = need(SDL_CreateWindow("UI-2 trial: SDL GPU", 1280, 720, SDL_WINDOW_HIGH_PIXEL_DENSITY), "window");
      if (!SDL_ClaimWindowForGPUDevice(t.gpu, w)) fail("window for the device");
      if (!waits && !SDL_SetGPUSwapchainParameters(t.gpu, w, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, SDL_GPU_PRESENTMODE_IMMEDIATE)) fail("no wait");
      for (int i = 0; i < frames; ++i) {
        for (SDL_Event e; SDL_PollEvent(&e);) if (e.type == SDL_EVENT_QUIT) i = frames;
        shown.start();
        SDL_GPUCommandBuffer* cmd = need(SDL_AcquireGPUCommandBuffer(t.gpu), "commands");
        t.draw(cmd);
        SDL_GPUTexture* screen = nullptr;
        uint32_t sw = 0, sh = 0;
        if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, w, &screen, &sw, &sh)) fail("screen");
        if (screen) {
          SDL_GPUBlitInfo b{};
          b.source.texture = t.colour; b.source.w = kWidth; b.source.h = kHeight;
          b.destination.texture = screen; b.destination.w = sw; b.destination.h = sh;
          b.filter = SDL_GPU_FILTER_LINEAR;
          SDL_BlitGPUTexture(cmd, &b);
        }
        SDL_SubmitGPUCommandBuffer(cmd);
        shown.stop();
      }
      shown.print(waits ? "one picture on the screen, with the screen's rhythm" : "one picture on the screen, as fast as it goes");
    }
    SDL_WaitForGPUIdle(t.gpu);
    std::fflush(stdout);
    SDL_Quit();
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "ui_trial_sdl: %s\n", e.what()); return 1; }
}
