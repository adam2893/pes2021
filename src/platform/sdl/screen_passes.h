// The original's own programs that work on whole pictures: light, glow, the colour tables. Each is a pair of shaders of the game's files, translated when the
// program runs (shader_translation.h), with one triangle over the whole target.
#pragma once
#include <SDL3/SDL_gpu.h>

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <tuple>
#include <vector>

#include "formats/shaders/shaders.h"

namespace pes::platform {

class ScreenPasses {
 public:
  enum class Mix { replaces, adds, dims };  // dims: what is there is multiplied
  // By Direct3D's numbers. What a program asks for and nobody hands over throws.
  struct Feed {
    std::array<SDL_GPUTexture*, 16> pictures{};
    std::array<std::span<const std::byte>, 8> blocks{};
    std::optional<uint32_t> coded;  // the picture with colours coded for a screen, if there is one
  };

  // `samplers`: those that the original's programs know as 8 to 15; both must live longer. Throws std::runtime_error.
  ScreenPasses(SDL_GPUDevice* device, std::span<SDL_GPUSampler* const, 8> samplers);
  ~ScreenPasses();
  ScreenPasses(const ScreenPasses&) = delete;
  ScreenPasses& operator=(const ScreenPasses&) = delete;

  using Program = std::shared_ptr<const pes::shaders::Program>;
  SDL_GPUSampler* sampler(uint32_t number) const { return samplers_[number - 8]; }
  // Inside a pass whose targets have these formats.
  void draw(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass, const Program& program, std::span<const SDL_GPUTextureFormat> targets, Mix mix, const Feed& feed);

 private:
  struct Made {
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    pes::shaders::Slots corner, pixel;
    bool across = false;  // its corners are places of the screen from -1 to 1, not parts of the picture
  };
  using Key = std::tuple<Program, std::vector<SDL_GPUTextureFormat>, Mix, std::optional<uint32_t>>;
  Made make(const Key& key) const;

  SDL_GPUDevice* device_;
  std::span<SDL_GPUSampler* const, 8> samplers_;
  SDL_GPUBuffer* corners_ = nullptr;  // three as parts of the picture, three as places of the screen
  std::map<Key, Made> made_;
};

}  // namespace pes::platform
