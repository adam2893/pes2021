// Gives SDL's GPU interface the original's own shaders: compiled Direct3D 11 programs are translated when the program runs, to SPIR-V (dxbc-spirv, MIT) and on
// Apple's systems on to Metal's language (SPIRV-Cross, Apache 2.0). Nothing of the original is stored in this program.
#pragma once
#include <SDL3/SDL_gpu.h>

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>

#include "formats/shaders/shaders.h"

namespace pes::platform {

// A shader and how to feed it. SDL's sampler slot i holds picture slots.textures[i] and sampler slots.samplers[i] of Direct3D; where one list is shorter, anything.
// Uniform block i is block slots.constants[i].
struct OriginalShader {
  SDL_GPUShader* shader = nullptr;  // the caller releases it
  pes::shaders::Needs needs;
  uint32_t samplers() const { return uint32_t(std::max(needs.slots.textures.size(), needs.slots.samplers.size())); }
};
// How much finer a picture the original's sampler of this number takes: 8 to 11 and 15 as it is, the others a quarter of a level (all 780 draws of a captured match).
constexpr float level_shift(uint32_t sampler) { return sampler < 8 || (sampler >= 12 && sampler <= 14) ? -0.25f : 0.0f; }

// Throws std::runtime_error when it cannot be translated or the card refuses it. `coded`: the number of a picture that holds a screen's coded colours (sRGB) and that the
// original looks at as such, which SDL cannot.
OriginalShader original_shader(SDL_GPUDevice* device, std::span<const uint8_t> code, bool vertex, std::optional<uint32_t> coded = {});

}  // namespace pes::platform
