// Draws a scene (engine/scene/scene.h) with the graphics card, through SDL's GPU interface. No other part of the program sees a type of this file but the
// windows that own a device. Order: shadows; what is solid and what sticks to it, with
// their properties, into five pictures by the original's own shaders (material_ways.h); light; what one can look through; exposure and the screen's curve.
#pragma once
#include <array>
#include <SDL3/SDL_gpu.h>

#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "material_ways.h"
#include "light_passes.h"
#include "screen_passes.h"
#include "scene/scene.h"

namespace pes::platform {

class SceneRenderer {
 public:
  // `format`: of the targets it will draw into. The device must live longer. Throws std::runtime_error.
  SceneRenderer(SDL_GPUDevice* device, SDL_GPUTextureFormat format);
  ~SceneRenderer();
  SceneRenderer(const SceneRenderer&) = delete;
  SceneRenderer& operator=(const SceneRenderer&) = delete;

  // Fills the target. Models and pictures stay on the card as long as somebody else holds them.
  void draw(SDL_GPUCommandBuffer* commands, const scene::Scene& scene, SDL_GPUTexture* target, uint32_t width, uint32_t height);

  size_t bytes() const { return bytes_; }  // of models and pictures on the card

  const std::map<std::string, std::string>& stood_in() const { return ways_.stood_in(); }  // see MaterialWays

  struct Eye {  // matrices as rows
    using Matrix = std::array<std::array<float, 4>, 4>;
    Matrix projection, view, both;
  };

 private:
  struct Texture { SDL_GPUTexture* texture; size_t bytes; };
  struct Mesh {
    SDL_GPUBuffer *vertices = nullptr, *indices = nullptr;
    size_t bytes = 0;
    std::vector<std::vector<scene::Box>> boxes;  // of each part
  };

  enum class Shadows { none, of_all, of_still, of_moving, on_pitch };  // what is drawn: the picture itself, what throws a shadow, or the shadow of a lamp on the pitch
  struct Bound { SDL_GPUTexture* texture; SDL_GPUSampler* sampler; };

  void bring(const scene::Scene& scene);
  Bound bound(const scene::Surface& surface, const Way& way, uint32_t slot, pes::shaders::Shape shape) const;
  Texture put_together(SDL_GPUCommandBuffer* commands, const scene::Marking& marking);
  Texture upload(SDL_GPUCopyPass* pass, const ftex::Texture& picture, pes::shaders::Shape shape);
  SDL_GPUBuffer* upload(SDL_GPUCopyPass* pass, const void* data, size_t size, SDL_GPUBufferUsageFlags usage);
  void match_size(uint32_t width, uint32_t height);
  void finish(SDL_GPUCommandBuffer* commands, const scene::Finish& how, SDL_GPUTexture* target);
  void draw_parts(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass, const scene::Scene& scene, const Eye& eye, const Eye& before, scene::Layer layer,
                  Shadows shadows = Shadows::none, const LightPasses::PitchLamp* lamp = nullptr);
  SceneBlock block_of(const scene::Scene& scene, const Eye& eye, const Eye& before) const;

  SDL_GPUDevice* device_;
  MaterialWays ways_;
  SDL_GPUGraphicsPipeline *compose_ = nullptr, *shade_ = nullptr, *shade_back_ = nullptr, *final_ = nullptr, *stamp_ = nullptr;
  SDL_GPUTextureFormat format_;
  std::array<SDL_GPUSampler*, 8> fixed_{};  // and by what they are for:
  SDL_GPUSampler *round_ = nullptr, *printed_ = nullptr, *clamped_ = nullptr, *nearer_ = nullptr, *points_ = nullptr, *points_clamped_ = nullptr;
  SDL_GPUTexture *shadow_ = nullptr, *empty_[3] = {}, *clear_air_ = nullptr, *white_ = nullptr, *pattern_ = nullptr;  // empty: one for each shape of picture
  SDL_GPUTexture *five_[5] = {}, *depth_ = nullptr, *light_ = nullptr;
  SDL_GPUTexture *small_ = nullptr, *glow_[3] = {};   // a quarter of the size each way: the picture, two to blur from one to the other, and the glow
  std::unique_ptr<ScreenPasses> passes_;
  std::unique_ptr<LightPasses> lamps_;
  std::weak_ptr<const scene::Lighting> far_light_;               // for which light and stadium the far shadow is drawn
  std::vector<std::weak_ptr<const scene::Model>> far_of_;
  uint32_t width_ = 0, height_ = 0;
  std::map<std::weak_ptr<const ftex::Texture>, Texture, std::owner_less<>> pictures_;
  std::map<std::weak_ptr<const scene::Marking>, Texture, std::owner_less<>> markings_;
  std::map<std::weak_ptr<const scene::Model>, Mesh, std::owner_less<>> meshes_;
  Eye eye_before_{};                                                                            // the picture before this one, for how things moved
  std::vector<std::pair<std::weak_ptr<const scene::Model>, std::vector<scene::Affine>>> before_;
  size_t bytes_ = 0;
};

// Where the camera sees a place: parts of the picture's width and height from the upper left corner, and how far in front of the camera (below 0: behind it).
std::array<float, 3> on_screen(const scene::Camera& camera, float shape, const scene::Point& place);

// The same picture without a window, as rows of RGBA.
std::vector<uint8_t> scene_picture(SDL_GPUDevice* device, const scene::Scene& scene, uint32_t width, uint32_t height);

}  // namespace pes::platform
