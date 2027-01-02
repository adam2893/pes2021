#include "screen_passes.h"

#include <cstring>
#include <stdexcept>
#include <string>

#include "gpu.h"
#include "shader_translation.h"

namespace pes::platform {
namespace {

using gpu::need;

constexpr float kCorners[6][4] = {{0, 0, 0, 1}, {2, 0, 0, 1}, {0, 2, 0, 1}, {-1, 1, 0, 1}, {3, 1, 0, 1}, {-1, -3, 0, 1}};

}  // namespace

ScreenPasses::ScreenPasses(SDL_GPUDevice* device, std::span<SDL_GPUSampler* const, 8> samplers) : device_(device), samplers_(samplers) {
  const SDL_GPUBufferCreateInfo info{SDL_GPU_BUFFERUSAGE_VERTEX, sizeof kCorners, 0};
  corners_ = need(SDL_CreateGPUBuffer(device, &info), "corners");
  const SDL_GPUTransferBufferCreateInfo up{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, sizeof kCorners, 0};
  SDL_GPUTransferBuffer* buffer = need(SDL_CreateGPUTransferBuffer(device, &up), "upload buffer");
  std::memcpy(need(SDL_MapGPUTransferBuffer(device, buffer, false), "upload buffer"), kCorners, sizeof kCorners);
  SDL_UnmapGPUTransferBuffer(device, buffer);
  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device), "commands");
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  const SDL_GPUTransferBufferLocation from{buffer, 0};
  const SDL_GPUBufferRegion to{corners_, 0, sizeof kCorners};
  SDL_UploadToGPUBuffer(pass, &from, &to, false);
  SDL_EndGPUCopyPass(pass);
  SDL_ReleaseGPUTransferBuffer(device, buffer);
  if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("upload");
}

ScreenPasses::~ScreenPasses() {
  for (auto& [key, m] : made_) SDL_ReleaseGPUGraphicsPipeline(device_, m.pipeline);
  SDL_ReleaseGPUBuffer(device_, corners_);
}

ScreenPasses::Made ScreenPasses::make(const Key& key) const {
  const auto& [program, formats, mix, coded] = key;
  const pes::shaders::Needs of_corner = pes::shaders::needs(program->vertex), of_pixel = pes::shaders::needs(program->pixel);
  Made m{nullptr, of_corner.slots, of_pixel.slots, false};
  std::vector<SDL_GPUVertexAttribute> attributes;
  for (const pes::shaders::Input& in : of_corner.inputs) {
    if (in.semantic.rfind("SV_", 0) == 0) continue;
    if (in.semantic != "POSITION" || in.index) throw std::runtime_error("corners without " + in.semantic + std::to_string(in.index));
    m.across = in.parts > 3;
    attributes.push_back({in.place, 0, m.across ? SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4 : SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0});
  }
  const auto release = [this](SDL_GPUShader* s) { SDL_ReleaseGPUShader(device_, s); };
  const std::unique_ptr<SDL_GPUShader, decltype(release)> corner(original_shader(device_, program->vertex, true).shader, release), pixel(original_shader(device_, program->pixel, false, coded).shader, release);
  std::vector<SDL_GPUColorTargetDescription> targets(formats.size());
  for (size_t i = 0; i < targets.size(); ++i) {
    targets[i].format = formats[i];
    if (mix == Mix::replaces) continue;
    auto& blend = targets[i].blend_state;
    blend.enable_blend = true;
    blend.src_color_blendfactor = blend.dst_color_blendfactor = blend.src_alpha_blendfactor = blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    if (mix == Mix::dims) {
      blend.src_color_blendfactor = blend.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
      blend.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
      blend.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    }
  }
  const SDL_GPUVertexBufferDescription buffer{0, sizeof kCorners[0], SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
  SDL_GPUGraphicsPipelineCreateInfo info{};
  info.vertex_shader = corner.get();
  info.fragment_shader = pixel.get();
  info.vertex_input_state = {&buffer, 1, attributes.data(), uint32_t(attributes.size())};
  info.target_info.color_target_descriptions = targets.data();
  info.target_info.num_color_targets = uint32_t(targets.size());
  m.pipeline = need(SDL_CreateGPUGraphicsPipeline(device_, &info), "drawing state");
  return m;
}

void ScreenPasses::draw(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass, const Program& program, std::span<const SDL_GPUTextureFormat> targets, Mix mix, const Feed& feed) {
  const Key key{program, {targets.begin(), targets.end()}, mix, feed.coded};
  auto at = made_.find(key);
  if (at == made_.end()) at = made_.emplace(key, make(key)).first;
  const Made& m = at->second;
  SDL_BindGPUGraphicsPipeline(pass, m.pipeline);
  const SDL_GPUBufferBinding corners{corners_, m.across ? uint32_t(sizeof kCorners / 2) : 0u};
  SDL_BindGPUVertexBuffers(pass, 0, &corners, 1);
  const auto blocks = [&](const std::vector<uint32_t>& numbers, auto&& push) {
    for (uint32_t i = 0; i < numbers.size(); ++i) {
      const auto& data = feed.blocks.at(numbers[i]);
      if (data.empty()) throw std::runtime_error("a picture program without its block " + std::to_string(numbers[i]));
      push(commands, i, data.data(), uint32_t(data.size()));
    }
  };
  blocks(m.corner.constants, SDL_PushGPUVertexUniformData);
  blocks(m.pixel.constants, SDL_PushGPUFragmentUniformData);
  // SDL hands over pictures and samplers in pairs; the shaders number them apart (see OriginalShader).
  std::array<SDL_GPUTextureSamplerBinding, 16> pairs;
  const size_t count = std::max(m.pixel.textures.size(), m.pixel.samplers.size());
  for (size_t i = 0; i < count; ++i) {
    SDL_GPUTexture* picture = feed.pictures.at(m.pixel.textures.at(std::min(i, m.pixel.textures.size() - 1)));
    if (!picture) throw std::runtime_error("a picture program without its picture " + std::to_string(m.pixel.textures[std::min(i, m.pixel.textures.size() - 1)]));
    pairs[i] = {picture, samplers_[i < m.pixel.samplers.size() ? m.pixel.samplers[i] - 8 : 0]};
  }
  if (count) SDL_BindGPUFragmentSamplers(pass, 0, pairs.data(), uint32_t(count));
  SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}

}  // namespace pes::platform
