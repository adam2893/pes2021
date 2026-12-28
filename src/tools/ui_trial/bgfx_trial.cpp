// Stage UI-2, trial of bgfx: the same as sdl_trial.cpp, through bgfx. A trial for the choice of the renderer (UI-R1), not part of the game.
// usage: ui_trial_bgfx <list.pul> --shaders <folder with vs_ui.bin and fs_ui.bin> [--frames N] [--window] [--free] [--driver metal|vulkan|d3d11|d3d12]
//   [--quarter: the shaders in the folder are the original's, translated; they write a quarter of the brightness]
#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>

#include <fstream>
#include <iterator>
#include <unordered_map>

#include "list_file.h"
#include "measure.h"

using namespace pes::ui;
using namespace pes::ui::trial;

namespace {

bgfx::ShaderHandle shader(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot open " + path);
  const std::string code{std::istreambuf_iterator<char>(f), {}};
  const bgfx::ShaderHandle h = bgfx::createShader(bgfx::copy(code.data(), uint32_t(code.size())));
  if (!bgfx::isValid(h)) throw std::runtime_error("shader refused: " + path);
  return h;
}

struct Trial {
  bgfx::ProgramHandle program;
  bgfx::UniformHandle picture_slot, rule;
  bgfx::TextureHandle colour, copy;
  bgfx::FrameBufferHandle target;
  bgfx::VertexBufferHandle vertices;
  std::vector<bgfx::TextureHandle> textures;   // 0 = white
  struct Call { uint32_t first, count, texture; Mask mask; float rule[8]; };
  std::vector<Call> calls;
  bool original = false;

  void build(const DrawList& list, const std::string& shaders) {
    program = bgfx::createProgram(shader(shaders + "/vs_ui.bin"), shader(shaders + "/fs_ui.bin"), true);
    picture_slot = bgfx::createUniform("s_picture", bgfx::UniformType::Sampler);
    rule = bgfx::createUniform("u_rule", bgfx::UniformType::Vec4, 2);
    colour = bgfx::createTexture2D(kWidth, kHeight, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT);
    copy = bgfx::createTexture2D(kWidth, kHeight, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    const bgfx::TextureHandle both[] = {colour, bgfx::createTexture2D(kWidth, kHeight, false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT_WRITE_ONLY)};
    target = bgfx::createFrameBuffer(2, both);
    std::vector<Vertex> all{{0, 0, 0, 0}, {2 * kWidth, 0, 0, 0}, {0, 2 * kHeight, 0, 0}};
    std::unordered_map<const Image*, uint32_t> at;
    const uint32_t white = 0xFFFFFFFF;
    constexpr uint64_t kSampler = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    textures.push_back(bgfx::createTexture2D(1, 1, false, 1, bgfx::TextureFormat::RGBA8, kSampler, bgfx::copy(&white, 4)));
    for (const Draw& d : list) {
      Call c{0, 3, 0, d.mask, {}};
      if (d.mask != Mask::close) c.first = uint32_t(all.size()), c.count = uint32_t(d.vertices.size()), all.insert(all.end(), d.vertices.begin(), d.vertices.end());
      if (d.image) {
        const auto [it, added] = at.emplace(d.image.get(), uint32_t(textures.size()));
        if (added) textures.push_back(bgfx::createTexture2D(uint16_t(d.image->width), uint16_t(d.image->height), false, 1, bgfx::TextureFormat::RGBA8, kSampler,
                                                            bgfx::copy(d.image->bytes.data(), uint32_t(d.image->bytes.size()))));
        c.texture = it->second;
      }
      std::copy_n(d.mul, 4, c.rule); std::copy_n(d.add, 4, c.rule + 4);
      calls.push_back(c);
    }
    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true).end();
    vertices = bgfx::createVertexBuffer(bgfx::copy(all.data(), uint32_t(all.size() * sizeof(Vertex))), layout);
  }

  void draw(bgfx::ViewId view, bgfx::FrameBufferHandle into, uint16_t w, uint16_t h) {
    bgfx::setViewMode(view, bgfx::ViewMode::Sequential);
    bgfx::setViewFrameBuffer(view, into);
    bgfx::setViewRect(view, 0, 0, w, h);
    bgfx::setViewClear(view, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL, 0x000000FFu, 1.0f, uint8_t(0));
    bgfx::touch(view);
    constexpr uint64_t kBlend = BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA, BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA);
    for (const Call& c : calls) {
      if (!c.count) continue;
      const bool writes_mask = c.mask == Mask::open || c.mask == Mask::close;
      bgfx::setState(writes_mask ? 0 : BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A | kBlend);
      if (c.mask != Mask::none)
        bgfx::setStencil((writes_mask ? BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_OP_PASS_Z_REPLACE : BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_OP_PASS_Z_KEEP) |
                         BGFX_STENCIL_FUNC_REF(c.mask == Mask::close ? 0 : 1) | BGFX_STENCIL_FUNC_RMASK(0xFF) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP);
      bgfx::setVertexBuffer(0, vertices, c.first, c.count);
      bgfx::setTexture(0, picture_slot, textures[c.texture]);
      if (original) bgfx::setTexture(8, picture_slot, textures[c.texture]);   // the place the original's own Direct3D code reads
      bgfx::setUniform(rule, c.rule, 2);
      bgfx::submit(view, program);
    }
  }

  std::vector<uint8_t> picture() {
    draw(0, target, kWidth, kHeight);
    bgfx::TextureRegion from, to;
    from.init(colour); to.init(copy);
    bgfx::blit(1, to, from);
    std::vector<uint8_t> out(kWidth * kHeight * 4);
    const uint32_t ready = bgfx::read(to, out.data());
    while (bgfx::frame() < ready) {}
    return out;
  }
};

}  // namespace

int main(int argc, char** argv) {
  try {
    std::string path, driver, shaders = ".";
    int frames = 300;
    bool in_window = false, waits = true, quarter = false;
    for (int i = 1; i < argc; ++i) {
      const std::string a = argv[i];
      if (a == "--window") in_window = true;
      else if (a == "--free") waits = false;   // does not wait for the screen
      else if (a == "--quarter") quarter = true;
      else if (a == "--frames" && i + 1 < argc) frames = std::stoi(argv[++i]);
      else if (a == "--driver" && i + 1 < argc) driver = argv[++i];
      else if (a == "--shaders" && i + 1 < argc) shaders = argv[++i];
      else path = a;
    }
    if (path.empty()) { std::fprintf(stderr, "usage: ui_trial_bgfx <list.pul> --shaders <folder> [--frames N] [--window] [--driver name]\n"); return 2; }
    if (!SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    const DrawList list = read_list(path);
    Times begin, one, shown;
    begin.start();
    bgfx::renderFrame();   // drawing stays on this thread
    bgfx::Init init;
    init.type = driver == "metal" ? bgfx::RendererType::Metal : driver == "vulkan" ? bgfx::RendererType::Vulkan : driver == "d3d11" ? bgfx::RendererType::Direct3D11
              : driver == "d3d12" ? bgfx::RendererType::Direct3D12 : bgfx::RendererType::Count;
    SDL_Window* w = nullptr;
    int sw = kWidth, sh = kHeight;
    if (in_window) {
      w = SDL_CreateWindow("UI-2 trial: bgfx", 1280, 720, SDL_WINDOW_HIGH_PIXEL_DENSITY);
      if (!w) throw std::runtime_error(SDL_GetError());
      SDL_GetWindowSizeInPixels(w, &sw, &sh);
      const SDL_PropertiesID p = SDL_GetWindowProperties(w);
      void* handle = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
      if (!handle) handle = SDL_GetPointerProperty(p, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
      init.swapChain.nwh = handle;
    }
    if (w) init.swapChain.width = uint32_t(sw), init.swapChain.height = uint32_t(sh);
    else init.swapChain.width = init.swapChain.height = 0;
    init.reset = waits ? BGFX_RESET_VSYNC : BGFX_RESET_NONE;
    if (!bgfx::init(init)) throw std::runtime_error("bgfx does not start");
    Trial t;
    t.original = quarter;
    t.build(list, shaders);
    const auto got = t.picture();
    begin.stop();
    std::printf("bgfx API %u, driver %s, %zu draws, %zu pictures\n", unsigned(BGFX_API_VERSION), bgfx::getRendererName(bgfx::getRendererType()), t.calls.size(), t.textures.size() - 1);
    compare(list, got, quarter ? "bgfx with the original's shader" : "bgfx", quarter ? 0.25f : 1);
    begin.print("start, upload and first picture");
    for (int i = 0; i < frames && !in_window; ++i) {   // without a window; each picture is read back, so that the card has finished it
      one.start();
      t.picture();
      one.stop();
    }
    one.print("one picture, drawn, finished by the graphics card and read back");
    for (int i = 0; i < frames && in_window; ++i) {
      for (SDL_Event e; SDL_PollEvent(&e);) if (e.type == SDL_EVENT_QUIT) i = frames;
      shown.start();
      t.draw(2, BGFX_INVALID_HANDLE, uint16_t(sw), uint16_t(sh));
      bgfx::frame();
      shown.stop();
    }
    shown.print(waits ? "one picture on the screen, with the screen's rhythm" : "one picture on the screen, as fast as it goes");
    std::fflush(stdout);
    bgfx::shutdown();
    SDL_Quit();
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "ui_trial_bgfx: %s\n", e.what()); return 1; }
}
