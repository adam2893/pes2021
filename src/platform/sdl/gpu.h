// Small helpers for drawing through SDL's GPU interface.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

namespace pes::platform::gpu {

[[noreturn]] inline void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }

template <class T>
T* need(T* made, const char* what) {
  if (!made) fail(what);
  return made;
}

// Draws one picture without a window, waits for it and gives it back as rows of RGBA. `draw` gets the commands and the target.
template <class Draw>
std::vector<uint8_t> picture_of(SDL_GPUDevice* device, uint32_t width, uint32_t height, Draw&& draw) {
  SDL_GPUTextureCreateInfo info{};
  info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
  info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
  info.width = width;
  info.height = height;
  info.layer_count_or_depth = info.num_levels = 1;
  const SDL_GPUTransferBufferCreateInfo back{SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, width * height * 4, 0};
  SDL_GPUTexture* target = need(SDL_CreateGPUTexture(device, &info), "picture");
  SDL_GPUTransferBuffer* buffer = need(SDL_CreateGPUTransferBuffer(device, &back), "picture");
  SDL_GPUCommandBuffer* commands = need(SDL_AcquireGPUCommandBuffer(device), "commands");
  draw(commands, target);
  SDL_GPUCopyPass* pass = SDL_BeginGPUCopyPass(commands);
  SDL_GPUTextureRegion from{};
  from.texture = target;
  from.w = width;
  from.h = height;
  from.d = 1;
  const SDL_GPUTextureTransferInfo to{buffer, 0, 0, 0};
  SDL_DownloadFromGPUTexture(pass, &from, &to);
  SDL_EndGPUCopyPass(pass);
  SDL_GPUFence* done = need(SDL_SubmitGPUCommandBufferAndAcquireFence(commands), "drawing");
  SDL_WaitForGPUFences(device, true, &done, 1);
  SDL_ReleaseGPUFence(device, done);
  std::vector<uint8_t> out(size_t(width) * height * 4);
  std::memcpy(out.data(), need(SDL_MapGPUTransferBuffer(device, buffer, false), "picture"), out.size());
  SDL_UnmapGPUTransferBuffer(device, buffer);
  SDL_ReleaseGPUTransferBuffer(device, buffer);
  SDL_ReleaseGPUTexture(device, target);
  return out;
}

}  // namespace pes::platform::gpu
