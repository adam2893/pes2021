// The blocks of numbers as the original's shaders expect them (docs/formats/shaders.md), in rows of four; what is left out here is nothing but lights, mist and crowds.
#pragma once
#include <array>

#include "gpu.h"
#include "scene/scene.h"

namespace pes::platform {

using Row = std::array<float, 4>;
using Matrix = std::array<Row, 4>;

struct SceneBlock {  // 2, of corners and points. The programs of light read other things in the rows 12 to 19: see LightPasses
  Matrix projection_view, projection, view, world_before, seen_before;
  Row eye, lens, size, exposure, mist[3], mist_colour, off_middle, shadow_sizes;
};
struct ObjectBlock { Matrix view_world, world; Row weights, local[9]; };  // 5
struct SystemBlock { Row param, info, size, light, time, more[3]; };      // 0
using Numbers = std::array<Row, 32>;                                      // 4

inline Matrix whole(const scene::Affine& a) { return {a[0], a[1], a[2], Row{0, 0, 0, 1}}; }

inline SDL_GPUTexture* make_texture(SDL_GPUDevice* device, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, uint32_t width, uint32_t height, uint32_t levels = 1,
                                    SDL_GPUTextureType type = SDL_GPU_TEXTURETYPE_2D, uint32_t layers = 1) {
  SDL_GPUTextureCreateInfo info{};
  info.type = type;
  info.format = format;
  info.usage = usage;
  info.width = width;
  info.height = height;
  info.layer_count_or_depth = layers;
  info.num_levels = levels;
  return gpu::need(SDL_CreateGPUTexture(device, &info), "texture");
}

}  // namespace pes::platform
