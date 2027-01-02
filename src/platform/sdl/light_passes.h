// Lights the five pictures of a scene with the original's own programs (docs/formats/light.md): light from all sides, the sun with the shadows of what moves and of the
// stadium, and both on the colours of the scene with the haze of the air. SceneRenderer draws the shadows' models; everything else is here.
#pragma once
#include <functional>

#include "scene/sunlight.h"
#include "scene_blocks.h"
#include "screen_passes.h"

namespace pes::platform {

class LightPasses {
 public:
  LightPasses(SDL_GPUDevice* device, ScreenPasses& passes) : device_(device), passes_(passes) {}
  ~LightPasses();
  LightPasses(const LightPasses&) = delete;
  LightPasses& operator=(const LightPasses&) = delete;

  // Draws what throws a shadow into a box of the sun (scene/sunlight.h), inside a pass that has only a depth, which grows towards the sun.
  using Draw = std::function<void(SDL_GPURenderPass* pass, const scene::Affine& box)>;
  // The stadium's own shadow: needed once for a stadium and a place of the sun.
  void shade_far(SDL_GPUCommandBuffer* commands, const scene::Lighting& how, const Draw& still);
  // Of what moves: for each picture.
  void shade_near(SDL_GPUCommandBuffer* commands, const scene::Lighting& how, const scene::Camera& camera, float shape, const Draw& moving);

  // By night: the shadows of what moves on the pitch. `moving` draws it once for each lamp, with the corners' blocks 2, 5 and 6; the rest is bound.
  struct PitchLamp { SDL_GPUGraphicsPipeline *bends = nullptr, *stiff = nullptr; std::array<Row, 3> local{}; };  // local: the first of block 5
  using DrawOnPitch = std::function<void(SDL_GPURenderPass* pass, const PitchLamp& lamp)>;
  void shade_pitch(SDL_GPUCommandBuffer* commands, const scene::Lighting::OnPitch& how, const SDL_GPUViewport& part, uint32_t width, uint32_t height, SDL_GPUTexture* share, const DrawOnPitch& moving);

  struct Five { SDL_GPUTexture *colours, *normals, *matter, *light, *depth; };  // `light`: what shines by itself; the other lights are added to it
  using Find = std::function<SDL_GPUTexture*(const scene::Picture&)>;           // where a picture lies on the card
  // `part`: of the pictures, that is drawn on. `scene`: with the camera's numbers.
  void light(SDL_GPUCommandBuffer* commands, const scene::Lighting& how, const SceneBlock& scene, const SDL_GPUViewport& part, const Five& five, const Find& find, SDL_GPUTexture* white, SDL_GPUTexture* target);

 private:
  void match_size(uint32_t width, uint32_t height);
  SDL_GPUGraphicsPipeline* pitch_way(const ScreenPasses::Program& program, uint32_t channel) const;

  SDL_GPUDevice* device_;
  ScreenPasses& passes_;
  SDL_GPUTexture *near_ = nullptr, *far_ = nullptr, *mirrored_ = nullptr, *shadow_ = nullptr;
  SDL_GPUTexture *on_pitch_ = nullptr, *on_pitch_soft_ = nullptr;  // one channel for a lamp
  std::array<PitchLamp, 4> pitch_ways_{};
  std::array<scene::Affine, 3> near_boxes_{};
  scene::Affine far_box_{};
  uint32_t width_ = 0, height_ = 0;
};

}  // namespace pes::platform
