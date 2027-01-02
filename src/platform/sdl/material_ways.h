// How each material is drawn: the original's own shaders for it with the drawing states the original uses (measured in a captured picture, docs/formats/shaders.md), or,
// where there are none or they ask for something that is not built yet, plain ones of our own in the same form.
#pragma once
#include <SDL3/SDL_gpu.h>

#include <map>
#include <memory>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "scene/scene.h"

namespace pes::platform {

// The five pictures that solid parts and stickers are drawn into: colour; direction; what it is made of; movement; light of its own. And the depth, 1 near and 0 far.
inline constexpr SDL_GPUTextureFormat kFive[] = {SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM, SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT,
                                                 SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT};
inline constexpr SDL_GPUTextureFormat kDepth = SDL_GPU_TEXTUREFORMAT_D32_FLOAT, kLight = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
inline constexpr SDL_GPUVertexBufferDescription kCorners{0, sizeof(fmdl::Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
std::vector<SDL_GPUVertexAttribute> own_attributes();
std::vector<SDL_GPUVertexAttribute> attributes_of(const pes::shaders::Needs& corner);  // what a shader of the original asks of a corner; throws
// The drawing state for one layer; `adds`: a sticker that only adds light. The shaders stay the caller's.
SDL_GPUGraphicsPipeline* material_pipeline(SDL_GPUDevice* device, SDL_GPUShader* corner, SDL_GPUShader* pixel, std::span<const SDL_GPUVertexBufferDescription> buffers,
                                           const std::vector<SDL_GPUVertexAttribute>& attributes, scene::Layer layer, bool both_sides, bool adds);

struct Way {
  SDL_GPUGraphicsPipeline* pipeline = nullptr;
  std::vector<uint32_t> corner_blocks, blocks;  // Direct3D's numbers of the constant blocks that the two shaders read
  std::vector<uint32_t> slots;                  // and of the pictures, with their shapes
  std::vector<pes::shaders::Shape> shapes;
  std::vector<uint32_t> samplers;               // Direct3D's numbers again: below 8 that of the picture with the same number, above see SceneRenderer
  std::vector<uint32_t> corner_slots, corner_samplers;  // the same of the shader for the corners: pictures that move them
  bool own = false;                             // one of ours: block 4 is the renderer's (Own), slots are base, normal and gloss
};

class MaterialWays {
 public:
  explicit MaterialWays(SDL_GPUDevice* device);
  ~MaterialWays();
  MaterialWays(const MaterialWays&) = delete;
  MaterialWays& operator=(const MaterialWays&) = delete;

  // Makes those that are missing, several side by side: a new shader takes the system a tenth of a second.
  void prepare(const std::vector<const scene::Surface*>& surfaces);
  const Way& of(const scene::Surface& surface) const;  // after prepare
  const std::map<std::string, std::string>& stood_in() const { return stood_in_; }  // techniques drawn in our own way although the original has a shader, and why

 private:
  using Key = std::tuple<std::shared_ptr<const pes::shaders::Program>, scene::Layer, bool, bool>;  // both sides; adds light only
  static Key key_of(const scene::Surface& surface);
  Way make(const Key& key) const;

  SDL_GPUDevice* device_;
  std::map<Key, Way> ways_;
  std::map<std::string, std::string> stood_in_;
};

}  // namespace pes::platform
