#include "shader_translation.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "dxbc/dxbc_container.h"
#include "dxbc/dxbc_converter.h"
#include "gpu.h"
#include "ir/ir_legalize.h"
#include "ir/passes/ir_pass_lower_io.h"
#include "spirv/spirv_builder.h"
#ifdef __APPLE__
#include "spirv_msl.hpp"
#endif

namespace pes::platform {
namespace {

using namespace dxbc_spv;

// Where SDL wants things (SDL_CreateGPUShader): pictures with their samplers, then buffers, in one set, constants in the next.
struct Places : spirv::ResourceMapping {
  const shaders::Slots& slots;
  bool vertex;
  Places(const shaders::Slots& s, bool v) : slots(s), vertex(v) {}
  static int find(const std::vector<uint32_t>& list, uint32_t slot) {
    const auto at = std::find(list.begin(), list.end(), slot);
    return at == list.end() ? -1 : int(at - list.begin());
  }
  spirv::DescriptorBinding mapDescriptor(ir::ScalarType type, uint32_t, uint32_t slot) override {
    const uint32_t set = vertex ? 0 : 2;
    int at = -1;
    if (type == ir::ScalarType::eCbv) {
      if (at = find(slots.constants, slot); at >= 0) return {set + 1, uint32_t(at)};
    } else if (type == ir::ScalarType::eSampler) {
      if (at = find(slots.samplers, slot); at >= 0) return {set, uint32_t(at)};
    } else if (type == ir::ScalarType::eSrv) {
      if (at = find(slots.textures, slot); at >= 0) return {set, uint32_t(at)};
      if (at = find(slots.buffers, slot); at >= 0) return {set, uint32_t(std::max(slots.textures.size(), slots.samplers.size()) + size_t(at))};
    }
    throw std::runtime_error("a shader of the original asks for a resource it does not declare");
  }
  uint32_t mapPushData(ir::ShaderStageMask) override { return 0; }
};

std::vector<uint32_t> to_spirv(std::span<const uint8_t> code, const shaders::Slots& slots, bool vertex) {
  ir::Builder builder;
  dxbc::Container container(util::ByteReader(code.data(), code.size()));
  if (!container) throw std::runtime_error("a shader of the original is damaged");
  dxbc::Converter::Options how{};
  how.name = "original";
  if (!dxbc::Converter(std::move(container), how).convertShader(builder)) throw std::runtime_error("a shader of the original cannot be translated");
  // As the translator's own program does it; every shader of the game was tried that way (ui-renderer-comparison.md).
  ir::CompileOptions compile{};
  compile.bufferOptions.useTypedForSparseFeedback = true;
  compile.bufferIndexing.allowDynamicIndexing = true;
  compile.cseOptions.relocateDescriptorLoad = true;
  compile.cseOptions.resolveOverlappingLoads = true;
  compile.descriptorIndexing.optimizeDescriptorIndexing = true;
  ir::legalizeIr(builder, compile);
  ir::LowerIoPass(builder).lowerSampleCountToSpecConstant(0u);
  spirv::SpirvBuilder::Options options{};
  options.floatControls2 = false;
  options.supportedRoundModesF16 = options.supportedRoundModesF32 = options.supportedRoundModesF64 = ir::RoundMode::eNearestEven | ir::RoundMode::eZero;
  options.supportedDenormModesF16 = options.supportedDenormModesF32 = options.supportedDenormModesF64 = ir::DenormMode::eFlush | ir::DenormMode::ePreserve;
  Places places(slots, vertex);
  spirv::SpirvBuilder out(builder, places, options);
  out.buildSpirvBinary();
  size_t size = 0;
  out.getSpirvBinary(size, nullptr);
  std::vector<uint32_t> words(size / 4);
  out.getSpirvBinary(size, words.data());
  return words;
}

// Makes a shader take what it reads from one picture as a screen's coded colours: behind each reading, the curve of sRGB is undone. Direct3D does so when a picture is
// looked at in another format than it was drawn in; SDL's pictures have one format.
std::vector<uint32_t> decoded(const std::vector<uint32_t>& words, uint32_t set, uint32_t place) {
  constexpr uint32_t kImport = 11, kInstruction = 12, kFloat = 22, kVector = 23, kImage = 25, kPointer = 32, kConstant = 43, kComposite = 44, kFunction = 54, kVariable = 59, kLoad = 61,
                     kDecorate = 71, kInsert = 82, kExtract = 81, kSampledImage = 86, kFirstSample = 87, kLastSample = 88, kFetch = 95, kAdd = 129, kTimes = 133, kBinding = 33, kSet = 34, kPower = 26, kMix = 46, kStep = 48;
  uint32_t next = words[3], library = 0, number = 0, four = 0;
  std::set<uint32_t> images, pointers, at_place, in_set, variables, pictures;  // `pictures`: loaded ones, with their sampler or without
  std::vector<uint32_t> out(words.begin(), words.begin() + 5);
  const auto put = [&](uint32_t what, std::initializer_list<uint32_t> rest) { out.push_back(uint32_t(rest.size() + 1) << 16 | what), out.insert(out.end(), rest); };
  std::array<uint32_t, 6> constants{};
  const std::array values{1 / 12.92f, 1 / 1.055f, 0.055f / 1.055f, 2.4f, 0.04045f};
  for (size_t i = 5; i < words.size(); i += words[i] >> 16) {
    const uint32_t what = words[i] & 0xffff, *w = &words[i];
    if (what == kImport && std::string_view(reinterpret_cast<const char*>(w + 2)) == "GLSL.std.450") library = w[1];
    if (what == kFloat && w[2] == 32) number = w[1];
    if (what == kVector && w[2] == number && w[3] == 4) four = w[1];
    if (what == kImage) images.insert(w[1]);
    if (what == kPointer && images.contains(w[3])) pointers.insert(w[1]);
    if (what == kDecorate && w[2] == kBinding && w[3] == place) at_place.insert(w[1]);
    if (what == kDecorate && w[2] == kSet && w[3] == set) in_set.insert(w[1]);
    if (what == kVariable && pointers.contains(w[1]) && at_place.contains(w[2]) && in_set.contains(w[2])) variables.insert(w[2]);
    if (what == kFunction && !constants[0]) {
      if (!library || !four || variables.empty()) break;
      for (size_t k = 0; k < values.size(); ++k) {
        const uint32_t one = next++;
        put(kConstant, {number, one, std::bit_cast<uint32_t>(values[k])});
        constants[k] = next++;
        put(kComposite, {four, constants[k], one, one, one, one});
      }
    }
    if ((what == kLoad && variables.contains(w[3])) || (what == kSampledImage && pictures.contains(w[3]))) pictures.insert(w[2]);
    const bool reads = (what == kFirstSample || what == kLastSample || what == kFetch) && pictures.contains(w[3]);
    out.insert(out.end(), w, w + (w[0] >> 16));
    if (!reads) continue;
    if (w[1] != four) throw std::runtime_error("a shader of the original reads coded colours in an unknown way");
    const uint32_t raw = next, low = next + 1, part = next + 2, sum = next + 3, high = next + 4, side = next + 5, mixed = next + 6, rest = next + 7;
    next += 8;
    out[out.size() - (w[0] >> 16) + 2] = raw;
    put(kTimes, {four, low, raw, constants[0]});
    put(kTimes, {four, part, raw, constants[1]});
    put(kAdd, {four, sum, part, constants[2]});
    put(kInstruction, {four, high, library, kPower, sum, constants[3]});
    put(kInstruction, {four, side, library, kStep, constants[4], raw});
    put(kInstruction, {four, mixed, library, kMix, low, high, side});
    put(kExtract, {number, rest, raw, 3});
    put(kInsert, {four, w[2], rest, mixed, 3});
  }
  if (next == words[3] || next == words[3] + 2 * values.size()) throw std::runtime_error("a shader of the original does not read the coded colours");
  out[3] = next;
  return out;
}

#ifdef __APPLE__
// What stands between the bracket before `at` and its partner, parted at the commas between; `at` moves to the partner.
std::vector<std::string> inside(const std::string& text, size_t& at) {
  std::vector<std::string> parts(1);
  for (int deep = 0;; ++at) {
    if (at >= text.size()) throw std::runtime_error("a shader of the original came out damaged");
    const char c = text[at];
    if (c == ')' && deep == 0) return parts;
    deep += c == '(' || c == '[' ? 1 : c == ')' || c == ']' ? -1 : 0;
    if (c == ',' && deep == 0) parts.emplace_back();
    else if (c != ' ' || !parts.back().empty()) parts.back() += c;
  }
}

// Metal's samplers know no shift of the picture's level (SDL leaves `mip_lod_bias` out there), so it goes into each reading.
void shift_levels(std::string& text, const std::vector<uint32_t>& samplers) {
  for (size_t i = 0; i < samplers.size(); ++i) {
    const float shift = level_shift(samplers[i]);
    const size_t place = text.find(" [[sampler(" + std::to_string(i) + ")]]");
    if (shift == 0 || place == std::string::npos) continue;
    const size_t name = text.rfind(' ', place - 1) + 1;
    const std::string reading = ".sample(" + text.substr(name, place - name) + ", ", more = std::to_string(shift), slope = std::to_string(std::exp2(shift));
    for (size_t at = 0; (at = text.find(reading, at)) != std::string::npos;) {
      const size_t from = at += reading.size();
      std::vector<std::string> parts = inside(text, at);
      const auto with = [&](std::string_view start) { return std::ranges::find_if(parts, [&](const std::string& p) { return p.starts_with(start); }); };
      if (const auto given = std::min({with("bias("), with("level(")}); given != parts.end()) {
        given->insert(given->find('(') + 1, more + " + (");
        *given += ')';
      } else if (const auto slopes = with("gradient"); slopes != parts.end()) {
        size_t open = slopes->find('(') + 1;
        std::string scaled = slopes->substr(0, open);
        for (const std::string& p : inside(*slopes, open)) scaled += (scaled.back() == '(' ? "(" : ", (") + p + ") * " + slope;
        *slopes = scaled + ')';
      } else {
        parts.insert(with("int2("), "bias(" + more + ")");  // an offset stands last
      }
      std::string whole;
      for (const std::string& p : parts) whole += (whole.empty() ? "" : ", ") + p;
      text.replace(from, at - from, whole);
      at = from;  // readings can stand inside readings
    }
  }
}

std::string to_metal(std::vector<uint32_t> words, const shaders::Needs& needs, bool vertex) {
  const shaders::Slots& slots = needs.slots;
  spirv_cross::CompilerMSL metal(std::move(words));
  auto options = metal.get_msl_options();
  options.set_msl_version(2, 3);
  metal.set_msl_options(options);
  const uint32_t set = vertex ? 0 : 2, pictures = uint32_t(std::max(slots.textures.size(), slots.samplers.size()));
  const auto place = [&](uint32_t in, uint32_t binding, uint32_t at) {
    spirv_cross::MSLResourceBinding b;
    b.stage = vertex ? spv::ExecutionModelVertex : spv::ExecutionModelFragment;
    b.desc_set = in;
    b.binding = binding;
    b.msl_buffer = b.msl_texture = b.msl_sampler = at;
    metal.add_msl_resource_binding(b);
  };
  for (uint32_t i = 0; i < pictures; ++i) place(set, i, i);
  for (uint32_t i = 0; i < slots.constants.size(); ++i) place(set + 1, i, i);
  for (uint32_t i = 0; i < slots.buffers.size(); ++i) place(set, pictures + i, uint32_t(slots.constants.size()) + i);
  // Metal wants what goes from corner to point in the same width on both sides; the translator leaves out what the point does not read.
  if (!vertex) for (const shaders::Input& in : needs.inputs) {
    if (in.semantic.starts_with("SV_") || !(in.parts & 1) || std::ranges::count(needs.inputs, in.place, &shaders::Input::place) > 1) continue;
    spirv_cross::MSLShaderInterfaceVariable whole;
    whole.location = in.place;
    whole.vecsize = uint32_t(std::bit_width(in.parts));
    metal.add_msl_shader_input(whole);
  }
  std::string text = metal.compile();
  // A value that is never used can come out as a variable of no type, which Metal refuses: take the line away.
  for (size_t at = 0; (at = text.find("    void _", at)) != std::string::npos;) {
    const size_t end = text.find('\n', at);
    if (text[end - 1] == ';' && text.substr(at, end - at).find('(') == std::string::npos) text.erase(at, end + 1 - at);
    else at = end;
  }
  if (!vertex) shift_levels(text, slots.samplers);
  return text;
}
#endif

}  // namespace

OriginalShader original_shader(SDL_GPUDevice* device, std::span<const uint8_t> code, bool vertex, std::optional<uint32_t> coded) {
  OriginalShader made;
  made.needs = pes::shaders::needs(code);
  const shaders::Slots& slots = made.needs.slots;
  std::vector<uint32_t> words = to_spirv(code, slots, vertex);
  if (coded) words = decoded(words, vertex ? 0 : 2, uint32_t(std::ranges::find(slots.textures, *coded) - slots.textures.begin()));
  SDL_GPUShaderCreateInfo info{};
  info.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
  info.num_samplers = made.samplers();
  info.num_uniform_buffers = uint32_t(slots.constants.size());
  info.num_storage_buffers = uint32_t(slots.buffers.size());
#ifdef __APPLE__
  const std::string text = to_metal(words, made.needs, vertex);
  info.format = SDL_GPU_SHADERFORMAT_MSL;
  info.entrypoint = "main0";
  info.code = reinterpret_cast<const Uint8*>(text.c_str());
  info.code_size = text.size() + 1;
#else
  info.format = SDL_GPU_SHADERFORMAT_SPIRV;
  info.entrypoint = "main";
  info.code = reinterpret_cast<const Uint8*>(words.data());
  info.code_size = words.size() * 4;
#endif
  made.shader = gpu::need(SDL_CreateGPUShader(device, &info), "a shader of the original");
  return made;
}

}  // namespace pes::platform
