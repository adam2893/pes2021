// Stage UI-2, trial (UI-R1): the made-up 3D load of scene.h through bgfx.
// usage: scene_bgfx <textures.put> <folder with shaders> <out: picture.rgba> <out: levels.res> [pictures] [driver]
#include <bgfx/bgfx.h>

#include <map>

#include "scene.h"

using namespace pes::ui::trial;

namespace {

bgfx::TextureFormat::Enum format(uint32_t k) {
  switch (k) {
    case 0: return bgfx::TextureFormat::BGRA8;
    case 2: return bgfx::TextureFormat::BC1;
    case 4: return bgfx::TextureFormat::BC3;
    case 6: return bgfx::TextureFormat::BC5;
    case 8: return bgfx::TextureFormat::BC7;
  }
  throw std::runtime_error("format " + std::to_string(k));
}

enum View : bgfx::ViewId { kShadowView, kMain, kBright, kAcross, kDown, kCompose, kLevelView, kCopy };

struct Trial {
  std::string dir;
  std::map<std::string, bgfx::ProgramHandle> programs;
  bgfx::UniformHandle rows, bones, rule, picture, shade_slot, normals_slot, glow;
  bgfx::VertexBufferHandle corners, stand, triangle;
  bgfx::IndexBufferHandle places;
  bgfx::TextureHandle shade, hdr, normals, half[2], final, final_copy, level, level_copy;
  bgfx::FrameBufferHandle shade_to, main_to, half_to[2], final_to, level_to;
  std::vector<bgfx::TextureHandle> textures;

  bgfx::ShaderHandle shader(const std::string& name) {
    const std::string code = file(dir + "/" + name + ".bin");
    const bgfx::ShaderHandle h = bgfx::createShader(bgfx::copy(code.data(), uint32_t(code.size())));
    if (!bgfx::isValid(h)) throw std::runtime_error("shader refused: " + name);
    return h;
  }
  void program(const char* name, const char* v, const char* p) {
    programs[name] = bgfx::createProgram(shader(v), shader(p), true);
    if (!bgfx::isValid(programs[name])) throw std::runtime_error(std::string("program refused: ") + name);
  }

  void load(const Scene& s, const std::vector<Packed>& packed) {
    program("shadow", "vs_shadow", "fs_none"); program("body", "vs_body", "fs_lit"); program("crowd", "vs_crowd", "fs_lit"); program("tint", "vs_full", "fs_tint");
    program("bright", "vs_full", "fs_bright"); program("blur", "vs_full", "fs_blur"); program("compose", "vs_full", "fs_compose"); program("level", "vs_full", "fs_level");
    rows = bgfx::createUniform("u_view_rows", bgfx::UniformType::Vec4, 8); bones = bgfx::createUniform("u_bones", bgfx::UniformType::Vec4, kBones * 3); rule = bgfx::createUniform("u_rule", bgfx::UniformType::Vec4);
    picture = bgfx::createUniform("s_picture", bgfx::UniformType::Sampler); shade_slot = bgfx::createUniform("s_shade", bgfx::UniformType::Sampler);
    normals_slot = bgfx::createUniform("s_normals", bgfx::UniformType::Sampler); glow = bgfx::createUniform("s_glow", bgfx::UniformType::Sampler);
    constexpr uint64_t kClamp = BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP;
    const auto drawn = [&](uint32_t w, uint32_t h, bgfx::TextureFormat::Enum f, uint64_t flags = kClamp) { return bgfx::createTexture2D(uint16_t(w), uint16_t(h), false, 1, f, BGFX_TEXTURE_RT | flags); };
    shade = drawn(kShadow, kShadow, bgfx::TextureFormat::D32F, kClamp | BGFX_SAMPLER_COMPARE_LESS);
    hdr = drawn(kWide, kHigh, bgfx::TextureFormat::RGBA16F); normals = drawn(kWide, kHigh, bgfx::TextureFormat::RGBA8); final = drawn(kWide, kHigh, bgfx::TextureFormat::RGBA8);
    level = drawn(kLevel, kLevel, bgfx::TextureFormat::RGBA32F);
    const bgfx::TextureHandle all[] = {hdr, normals, bgfx::createTexture2D(kWide, kHigh, false, 1, bgfx::TextureFormat::D24S8, BGFX_TEXTURE_RT_WRITE_ONLY)};
    shade_to = bgfx::createFrameBuffer(1, &shade); main_to = bgfx::createFrameBuffer(3, all); final_to = bgfx::createFrameBuffer(1, &final); level_to = bgfx::createFrameBuffer(1, &level);
    for (int k = 0; k < 2; ++k) half[k] = drawn(kWide / 2, kHigh / 2, bgfx::TextureFormat::RGBA16F), half_to[k] = bgfx::createFrameBuffer(1, &half[k]);
    constexpr uint64_t kBack = BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK;
    final_copy = bgfx::createTexture2D(kWide, kHigh, false, 1, bgfx::TextureFormat::RGBA8, kBack);
    level_copy = bgfx::createTexture2D(kLevel, kLevel, false, 1, bgfx::TextureFormat::RGBA32F, kBack);
    bgfx::VertexLayout corner, instance, point;
    corner.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).add(bgfx::Attrib::Normal, 3, bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Indices, 4, bgfx::AttribType::Uint8, false, true).add(bgfx::Attrib::Weight, 4, bgfx::AttribType::Uint8, true).end();
    instance.begin().add(bgfx::Attrib::TexCoord7, 4, bgfx::AttribType::Float).add(bgfx::Attrib::TexCoord6, 4, bgfx::AttribType::Float).end();
    point.begin().add(bgfx::Attrib::Position, 3, bgfx::AttribType::Float).end();
    corners = bgfx::createVertexBuffer(bgfx::copy(s.corners.data(), uint32_t(s.corners.size() * sizeof(Corner))), corner);
    stand = bgfx::createVertexBuffer(bgfx::copy(s.stand.data(), uint32_t(s.stand.size() * sizeof(Instance))), instance);
    const float three[] = {0, 0, 0, 2, 0, 0, 0, 2, 0};
    triangle = bgfx::createVertexBuffer(bgfx::copy(three, sizeof three), point);
    places = bgfx::createIndexBuffer(bgfx::copy(s.places.data(), uint32_t(s.places.size() * 4)), BGFX_BUFFER_INDEX32);
    for (const Packed& p : packed) {
      // without the count bgfx makes all levels down to 1x1; the original's textures stop at 4x4, and the rest would stay empty
      textures.push_back(bgfx::createTexture2D(uint16_t(p.width), uint16_t(p.height), true, 1, format(p.format), BGFX_TEXTURE_MIP_COUNT(p.levels.size())));
      for (uint8_t l = 0; l < p.levels.size(); ++l)
        bgfx::updateTexture2D(textures.back(), 0, l, 0, 0, uint16_t(std::max(1u, p.width >> l)), uint16_t(std::max(1u, p.height >> l)), bgfx::copy(p.levels[l].data(), uint32_t(p.levels[l].size())));
    }
  }

  void view(bgfx::ViewId v, bgfx::FrameBufferHandle to, uint32_t w, uint32_t h, uint16_t clear = BGFX_CLEAR_COLOR) {
    bgfx::setViewMode(v, bgfx::ViewMode::Sequential); bgfx::setViewFrameBuffer(v, to); bgfx::setViewRect(v, 0, 0, uint16_t(w), uint16_t(h)); bgfx::setViewClear(v, clear, 0u, 1.0f, uint8_t(0));
  }
  void full(bgfx::ViewId v, const char* name, uint64_t state = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A) {
    bgfx::setState(state); bgfx::setVertexBuffer(0, triangle); bgfx::submit(v, programs[name]);
  }

  void draw(const Scene& s, float time) {
    constexpr uint64_t kColour = BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A, kDeep = BGFX_STATE_WRITE_Z | BGFX_STATE_DEPTH_TEST_LESS;
    std::array<Block, kBodies> blocks;
    for (uint32_t i = 0; i < kBodies; ++i) blocks[i] = Scene::block(int(i), time);
    const Block still = Scene::block(-1, 0);
    const auto mesh = [&](const Scene::Part& p, const Block& b, const bgfx::TextureHandle* t) {
      bgfx::setVertexBuffer(0, corners); bgfx::setIndexBuffer(places, p.first, p.count);
      bgfx::setUniform(rows, &b, 8);
      if (t) bgfx::setTexture(0, picture, *t), bgfx::setTexture(1, shade_slot, shade);
    };
    view(kShadowView, shade_to, kShadow, kShadow, BGFX_CLEAR_DEPTH);
    view(kMain, main_to, kWide, kHigh, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH | BGFX_CLEAR_STENCIL);
    for (const Block& b : blocks) { mesh(s.body, b, nullptr); bgfx::setUniform(bones, &b[8], kBones * 3); bgfx::setState(kDeep); bgfx::submit(kShadowView, programs["shadow"]); }
    for (const Block& b : blocks) {
      mesh(s.body, b, &textures[0]); bgfx::setUniform(bones, &b[8], kBones * 3); bgfx::setState(kColour | kDeep);
      bgfx::setStencil(BGFX_STENCIL_TEST_ALWAYS | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_FUNC_RMASK(0xFF) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_REPLACE);
      bgfx::submit(kMain, programs["body"]);
    }
    mesh(s.field, still, &textures[8]); bgfx::setUniform(bones, &still[8], kBones * 3); bgfx::setState(kColour | kDeep); bgfx::submit(kMain, programs["body"]);
    mesh(s.box, still, &textures[6]); bgfx::setInstanceDataBuffer(stand, 0, kStand); bgfx::setState(kColour | kDeep); bgfx::submit(kMain, programs["crowd"]);
    bgfx::setStencil(BGFX_STENCIL_TEST_EQUAL | BGFX_STENCIL_FUNC_REF(1) | BGFX_STENCIL_FUNC_RMASK(0xFF) | BGFX_STENCIL_OP_FAIL_S_KEEP | BGFX_STENCIL_OP_FAIL_Z_KEEP | BGFX_STENCIL_OP_PASS_Z_KEEP);
    full(kMain, "tint", kColour | BGFX_STATE_BLEND_ADD);
    view(kBright, half_to[0], kWide / 2, kHigh / 2); bgfx::setTexture(0, picture, hdr); full(kBright, "bright");
    for (int k = 0; k < 2; ++k) {
      const float r[4] = {k ? 0 : 2.f / kWide, k ? 2.f / kHigh : 0, 0, 0};
      const bgfx::ViewId v = k ? kDown : kAcross;
      view(v, half_to[1 - k], kWide / 2, kHigh / 2); bgfx::setUniform(rule, r); bgfx::setTexture(0, picture, half[k]); full(v, "blur");
    }
    view(kCompose, final_to, kWide, kHigh);
    bgfx::setTexture(0, picture, hdr); bgfx::setTexture(1, normals_slot, normals); bgfx::setTexture(2, glow, half[0]);
    full(kCompose, "compose");
  }

  std::vector<uint8_t> back(bgfx::TextureHandle from, bgfx::TextureHandle to, size_t n) {
    bgfx::TextureRegion a, b;
    a.init(from); b.init(to);
    bgfx::blit(kCopy, b, a);
    std::vector<uint8_t> out(n);
    const uint32_t ready = bgfx::read(b, out.data());
    while (bgfx::frame() < ready) {}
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
    const std::string driver = argc > 6 ? argv[6] : "";
    const auto empty = memory();
    const double begin = now();
    bgfx::renderFrame();   // drawing stays on this thread
    bgfx::Init init;
    init.type = driver == "metal" ? bgfx::RendererType::Metal : driver == "vulkan" ? bgfx::RendererType::Vulkan : driver == "d3d11" ? bgfx::RendererType::Direct3D11
              : driver == "d3d12" ? bgfx::RendererType::Direct3D12 : bgfx::RendererType::Count;
    init.swapChain.width = init.swapChain.height = 0;
    init.reset = BGFX_RESET_NONE;
    if (!bgfx::init(init)) throw std::runtime_error("bgfx does not start");
    Trial t;
    t.dir = argv[2];
    t.load(s, packed);
    t.draw(s, 0.4f);
    const auto picture = t.back(t.final, t.final_copy, size_t(kWide) * kHigh * 4);
    const double start = now() - begin;
    save(argv[3], picture.data(), picture.size());
    std::ofstream levels(argv[4], std::ios::binary);
    for (size_t i = 0; i < packed.size(); ++i)
      for (const uint32_t l : {0u, 3u}) {
        if (l >= packed[i].levels.size()) continue;
        const float r[4] = {float(kLevel) / float(packed[i].width >> l), float(kLevel) / float(packed[i].height >> l), float(l), 0};
        t.view(kLevelView, t.level_to, kLevel, kLevel);
        bgfx::setUniform(t.rule, r); bgfx::setTexture(0, t.picture, t.textures[i], BGFX_SAMPLER_POINT); t.full(kLevelView, "level");
        const auto got = t.back(t.level, t.level_copy, kLevel * kLevel * 16);
        char name[40]{};
        std::snprintf(name, sizeof name, "format%u_%zu_level%u", packed[i].format, i, l);
        const uint32_t n = 64;
        levels.write(name, 40).write(reinterpret_cast<const char*>(&n), 4).write(reinterpret_cast<const char*>(got.data()), std::streamsize(got.size()));
      }
    const double from = now(), work = worked();
    for (int i = 0; i < pictures; ++i) {
      t.draw(s, float(i) / 60);
      bgfx::frame();
    }
    t.back(t.final, t.final_copy, size_t(kWide) * kHigh * 4);
    if (pictures) report((std::string("bgfx, ") + bgfx::getRendererName(bgfx::getRendererType())).c_str(), start, now() - from, worked() - work, pictures, empty, memory());
    std::fflush(stdout);
    bgfx::shutdown();
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "scene_bgfx: %s\n", e.what()); return 1; }
}
