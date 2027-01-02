#include "shader_translation.h"

#include <algorithm>
#include <bit>
#include <cmath>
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

OriginalShader original_shader(SDL_GPUDevice* device, std::span<const uint8_t> code, bool vertex) {
  OriginalShader made;
  made.needs = pes::shaders::needs(code);
  const shaders::Slots& slots = made.needs.slots;
  const std::vector<uint32_t> words = to_spirv(code, slots, vertex);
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
