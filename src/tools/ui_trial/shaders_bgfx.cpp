// Stage UI-2, trial (UI-R1): runs the original's translated pixel shaders through bgfx on the Mac with the input of shader_case.h.
// bgfx knows one constant buffer for each stage. So all buffers of a shader are laid one after the other into that one, and the text is exchanged inside a file of bgfx's own format.
// usage: shaders_bgfx <cases.txt> <folder with <name>.metal> <results> <folder with vs_ui.bin and fs_ui.bin for Metal>
#include <bgfx/bgfx.h>

#include <cstring>
#include <map>
#include <regex>

#include "shader_case.h"

using namespace pes::ui::trial;

namespace {
// bgfx's file: numbers and names, the length of the text, the text, more numbers.
bgfx::ShaderHandle foreign(const std::string& frame, std::string text, const std::string& entry) {
  text = std::regex_replace(text, std::regex("\\b" + entry + "\\("), "xlatMtlMain(");
  const size_t at = frame.find("#include <metal_stdlib>");
  uint32_t size = 0;
  std::memcpy(&size, frame.data() + at - 4, 4);
  const uint32_t mine = uint32_t(text.size());
  std::string out = frame.substr(0, at - 4) + std::string(reinterpret_cast<const char*>(&mine), 4) + text + frame.substr(at + size);
  return bgfx::createShader(bgfx::copy(out.data(), uint32_t(out.size())));
}

std::string one_buffer(const Case& c, std::string text) {
  if (c.buffers.empty()) return text;
  std::string all = "struct OneBuffer {\n", in;
  for (const Buffer& b : c.buffers) {
    const std::string n = std::to_string(b.slot);
    all += "  float4 u_b" + n + "[" + std::to_string(b.size) + "];\n";
    in += "  constant cb" + n + "_buf& cb" + n + " = *reinterpret_cast<constant cb" + n + "_buf*>(&_mtl_u.u_b" + n + "[0]);\n";
  }
  const size_t head = text.find("fragment main0_out main0(");
  std::string first = text.substr(0, head), rest = text.substr(head);
  const size_t body = rest.find("\n{\n") + 3;
  std::string sign = std::regex_replace(rest.substr(0, body), std::regex("(, )?constant cb\\d+_buf& cb\\d+ \\[\\[buffer\\(\\d+\\)\\]\\]"), "");
  sign = std::regex_replace(sign, std::regex("main0\\((, )?"), "main0(");
  sign.insert(sign.find("main0(") + 6, sign.find("main0()") == std::string::npos ? "constant OneBuffer& _mtl_u [[buffer(0)]], " : "constant OneBuffer& _mtl_u [[buffer(0)]]");
  return first + all + "};\n" + sign + in + rest.substr(body);
}
}  // namespace

int main(int argc, char** argv) {
  try {
    if (argc < 5) return 2;
    const std::string dir = std::string(argv[2]) + "/", frame_vs = read_file(std::string(argv[4]) + "/vs_ui.bin"), frame_fs = read_file(std::string(argv[4]) + "/fs_ui.bin");
    bgfx::renderFrame();
    bgfx::Init init;
    init.type = bgfx::RendererType::Metal;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) throw std::runtime_error("bgfx does not start");
    const auto cases = read_cases(argv[1]);
    std::map<uint32_t, bgfx::UniformHandle> buffer;
    std::map<uint32_t, uint32_t> largest;
    for (const Case& c : cases) for (const Buffer& b : c.buffers) largest[b.slot] = std::max(largest[b.slot], b.size);
    for (const auto& [slot, size] : largest) buffer[slot] = bgfx::createUniform(("u_b" + std::to_string(slot)).c_str(), bgfx::UniformType::Vec4, uint16_t(size));
    const bgfx::UniformHandle any = bgfx::createUniform("s_any", bgfx::UniformType::Sampler);
    bgfx::TextureHandle target[8], copy[8];
    for (int i = 0; i < 8; ++i) {
      target[i] = bgfx::createTexture2D(kSide, kSide, false, 1, bgfx::TextureFormat::RGBA32F, BGFX_TEXTURE_RT);
      copy[i] = bgfx::createTexture2D(kSide, kSide, false, 1, bgfx::TextureFormat::RGBA32F, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    }
    std::map<std::string, bgfx::TextureHandle> made;
    const auto texture = [&](const Texture& t) {
      const auto [it, added] = made.try_emplace(std::to_string(t.slot) + t.kind);
      if (!added) return it->second;
      const auto colours = texture_data(t);
      const auto depths = depth_data(t);
      const bgfx::Memory* m = is_depth(t) ? bgfx::copy(depths.data(), uint32_t(depths.size() * 4)) : bgfx::copy(colours.data(), uint32_t(colours.size()));
      const auto f = is_depth(t) ? bgfx::TextureFormat::D32F : bgfx::TextureFormat::RGBA8;
      return it->second = t.kind == "cube" ? bgfx::createTextureCube(kSide, false, 1, f, 0, m) : t.kind == "3d" ? bgfx::createTexture3D(kSide, kSide, kSide, false, f, 0, m)
                                           : bgfx::createTexture2D(kSide, kSide, false, uint16_t(layers(t.kind)), f, 0, m);
    };
    const float nothing[] = {kNothing, kNothing, kNothing, kNothing};
    bgfx::setPaletteColor(0, nothing);
    Results results(argv[3]);
    size_t ran = 0, refused = 0, merged = 0;
    for (const Case& c : cases) {
      const std::string text = read_file(dir + c.name + ".metal");
      results.f.flush();   // bgfx ends the program at a text it cannot use
      const bgfx::ProgramHandle p = bgfx::createProgram(foreign(frame_vs, text, "vs"), foreign(frame_fs, one_buffer(c, text), "main0"), true);
      if (!bgfx::isValid(p)) { results.put(c.name, 0, {}); ++refused; continue; }
      merged += c.buffers.size() > 1;
      const bgfx::FrameBufferHandle fb = bgfx::createFrameBuffer(uint8_t(c.targets), target);
      bgfx::setViewFrameBuffer(0, fb);
      bgfx::setViewRect(0, 0, 0, kSide, kSide);
      bgfx::setViewClear(0, BGFX_CLEAR_COLOR, 1.0f, uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0), uint8_t(0));
      bgfx::touch(0);
      for (const Buffer& b : c.buffers) { const auto data = buffer_data(b); bgfx::setUniform(buffer[b.slot], data.data(), uint16_t(b.size)); }
      const size_t pairs = std::max(c.textures.size(), c.samplers.size());
      for (size_t i = 0; i < pairs; ++i) bgfx::setTexture(uint8_t(i), any, texture(i < c.textures.size() ? c.textures[i] : Texture{0, "2d"}), i < c.samplers.size() && c.samplers[i].compares ? BGFX_SAMPLER_COMPARE_LEQUAL : 0u);
      bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
      bgfx::setVertexCount(3);
      bgfx::submit(0, p);
      std::vector<float> out(size_t(kSide * kSide * 4) * c.targets);
      uint32_t ready = 0;
      for (uint32_t i = 0; i < c.targets; ++i) {
        bgfx::TextureRegion from, to;
        from.init(target[i]); to.init(copy[i]);
        bgfx::blit(1, to, from);
        ready = bgfx::read(to, out.data() + size_t(kSide * kSide * 4) * i);
      }
      while (bgfx::frame() < ready) {}
      bgfx::destroy(fb);
      bgfx::destroy(p);
      results.put(c.name, c.targets, out);
      ++ran;
    }
    std::printf("bgfx, %s: %zu shaders ran, %zu refused; in %zu of them several constant buffers were made one\n", bgfx::getRendererName(bgfx::getRendererType()), ran, refused, merged);
    std::fflush(stdout);
    bgfx::shutdown();
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "shaders_bgfx: %s\n", e.what()); return 1; }
}
