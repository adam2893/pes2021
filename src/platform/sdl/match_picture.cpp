#include "match_picture.h"

#include <algorithm>

#include "gpu.h"

namespace pes::platform {

MatchPicture::MatchPicture(SDL_Renderer* renderer, const std::string& data_dir, const std::string& mods_dir, const std::string& ground)
    : renderer_(renderer), device_(gpu::need(SDL_GetGPURendererDevice(renderer), "graphics card of the window")), match_(data_dir, mods_dir, ground), scenes_(device_, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) {}

MatchPicture::~MatchPicture() {
  SDL_DestroyTexture(shown_);
  SDL_ReleaseGPUTexture(device_, target_);
}

void MatchPicture::draw(const Practice& practice, bool near, int width, int height) {
  int out_width = 0, out_height = 0;
  if (!SDL_GetCurrentRenderOutputSize(renderer_, &out_width, &out_height)) gpu::fail("size of the window");
  const float scale = std::max(0.25f, std::min(float(out_width) / float(width), float(out_height) / float(height)));
  const uint32_t w = uint32_t(float(width) * scale), h = uint32_t(float(height) * scale);
  if (w != width_ || h != height_) {
    SDL_DestroyTexture(shown_);
    SDL_ReleaseGPUTexture(device_, target_);
    SDL_GPUTextureCreateInfo info{};
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = w, info.height = h;
    info.layer_count_or_depth = info.num_levels = 1;
    target_ = gpu::need(SDL_CreateGPUTexture(device_, &info), "picture of the match");
    const SDL_PropertiesID p = SDL_CreateProperties();
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_FORMAT_NUMBER, SDL_PIXELFORMAT_RGBA32);
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_ACCESS_NUMBER, SDL_TEXTUREACCESS_TARGET);
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_WIDTH_NUMBER, w);
    SDL_SetNumberProperty(p, SDL_PROP_TEXTURE_CREATE_HEIGHT_NUMBER, h);
    SDL_SetPointerProperty(p, SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER, target_);
    shown_ = SDL_CreateTextureWithProperties(renderer_, p);
    SDL_DestroyProperties(p);
    SDL_SetTextureBlendMode(gpu::need(shown_, "picture of the match"), SDL_BLENDMODE_NONE);
    width_ = w, height_ = h;
  }
  SDL_GPUCommandBuffer* commands = gpu::need(SDL_AcquireGPUCommandBuffer(device_), "commands");
  scenes_.draw(commands, match_.of(practice, near), target_, width_, height_);
  if (!SDL_SubmitGPUCommandBuffer(commands)) gpu::fail("drawing");
  SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255), SDL_RenderClear(renderer_);  // the bars of a window of another shape: else what was in the memory shows
  SDL_RenderTexture(renderer_, shown_, nullptr, nullptr);
}

void MatchPicture::mark(int player, int width, int height) const {
  if (!match_.bones_of(player)) return;
  const scene::Point head = match_.head_of(player);
  const auto [x, y, far] = on_screen(match_.scene().camera, float(width) / float(height), {head.x, head.y + 0.35f, head.z});
  if (far <= 0) return;
  for (int n = 0; n < 9; ++n) SDL_RenderLine(renderer_, x * float(width) - float(n), y * float(height) - float(n), x * float(width) + float(n), y * float(height) - float(n));
}

}  // namespace pes::platform
