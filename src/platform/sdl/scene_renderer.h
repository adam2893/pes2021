// Draws a scene (engine/scene/scene.h) with the graphics card, through SDL's GPU interface. No other part of the program sees a type of this file but the
// windows that own a device. Order: shadows, the scene in linear light with four samples a pixel, then exposure and the screen's curve.
#pragma once
#include <array>
#include <SDL3/SDL_gpu.h>

#include <map>
#include <memory>
#include <utility>
#include <vector>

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

 private:
  enum Way { one_side, both_sides, over, kWays };  // over: laid over what is there
  struct Texture { SDL_GPUTexture* texture; size_t bytes; };
  struct Mesh { SDL_GPUBuffer *vertices, *indices; size_t bytes; };
  using PictureKey = std::pair<std::weak_ptr<const ftex::Texture>, bool>;  // and whether it holds colours
  struct Before { bool operator()(const PictureKey& a, const PictureKey& b) const; };

  void bring(const scene::Scene& scene);
  Texture put_together(SDL_GPUCommandBuffer* commands, const scene::Marking& marking);
  Texture upload(SDL_GPUCopyPass* pass, const ftex::Texture& picture, bool colours);
  SDL_GPUBuffer* upload(SDL_GPUCopyPass* pass, const void* data, size_t size, SDL_GPUBufferUsageFlags usage);
  void bring_bones(SDL_GPUCommandBuffer* commands, const scene::Scene& scene);
  void match_size(uint32_t width, uint32_t height);
  SDL_GPUTexture* texture_of(const scene::Picture& picture, bool colours) const;
  void draw_parts(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass, const scene::Scene& scene, bool shadows, bool laid_over);

  SDL_GPUDevice* device_;
  SDL_GPUGraphicsPipeline *ways_[kWays] = {}, *shade_ = nullptr, *final_ = nullptr, *stamp_ = nullptr;
  SDL_GPUSampler *round_ = nullptr, *clamped_ = nullptr, *nearer_ = nullptr;
  SDL_GPUTexture *shadow_ = nullptr, *white_ = nullptr, *samples_ = nullptr, *depth_ = nullptr, *light_ = nullptr;
  uint32_t width_ = 0, height_ = 0;
  std::map<PictureKey, Texture, Before> pictures_;
  std::map<std::weak_ptr<const scene::Marking>, Texture, std::owner_less<>> markings_;
  std::map<std::weak_ptr<const scene::Model>, Mesh, std::owner_less<>> meshes_;
  SDL_GPUBuffer* bones_ = nullptr;
  SDL_GPUTransferBuffer* bones_upload_ = nullptr;
  uint32_t bone_room_ = 0;  // bytes
  size_t bytes_ = 0;
};

// Where the camera sees a place: parts of the picture's width and height from the upper left corner, and how far in front of the camera (below 0: behind it).
std::array<float, 3> on_screen(const scene::Camera& camera, float shape, const scene::Point& place);

// The same picture without a window, as rows of RGBA.
std::vector<uint8_t> scene_picture(SDL_GPUDevice* device, const scene::Scene& scene, uint32_t width, uint32_t height);

}  // namespace pes::platform
