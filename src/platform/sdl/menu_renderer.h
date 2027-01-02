// Draws a menu's list (ui/draw_list.h) with the graphics card, through SDL's GPU interface. The software drawer (ui/raster.h) is the reference it is
// compared with. No other part of the program sees a type of this file: a menu hands over a ui::DrawList, whoever draws it.
#pragma once
#include <SDL3/SDL_gpu.h>

#include <functional>
#include <map>
#include <memory>
#include <vector>

#include "ui/draw_list.h"

namespace pes::platform {

// The systems this program asks SDL for: Metal and Vulkan, not Direct3D 12 (register UI-R5). Throws std::runtime_error.
SDL_GPUDevice* menu_device();

// Where the 16:9 stage lies in a target of another shape: in the middle, as large as it fits.
struct StagePlace { float x, y, width, height; };
StagePlace stage_place(uint32_t width, uint32_t height);

class MenuRenderer {
 public:
  // `format`: of the targets it will draw into. The device must live longer. Throws std::runtime_error.
  MenuRenderer(SDL_GPUDevice* device, SDL_GPUTextureFormat format);
  ~MenuRenderer();
  MenuRenderer(const MenuRenderer&) = delete;
  MenuRenderer& operator=(const MenuRenderer&) = delete;

  // Fills the picture before the list is drawn over it. The format is the one of the constructor.
  using Below = std::function<void(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, uint32_t width, uint32_t height)>;
  // Clears the target to black, or has it filled, and draws the list at the target's own resolution. Pictures stay on the card as long as somebody else holds them.
  void draw(SDL_GPUCommandBuffer* commands, const ui::DrawList& list, SDL_GPUTexture* target, uint32_t width, uint32_t height, const Below& below = {});

  size_t picture_bytes() const { return picture_bytes_; }   // on the card

 private:
  struct Texture { SDL_GPUTexture* texture; size_t bytes; };

  SDL_GPUTexture* make_texture(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, uint32_t width, uint32_t height);
  Texture upload(const ui::Image& picture);
  void submit_uploads();
  void bring_pictures(const ui::DrawList& list);
  void bring_corners(SDL_GPUCommandBuffer* commands, const ui::DrawList& list, const StagePlace& at, uint32_t width, uint32_t height);
  void match_size(uint32_t width, uint32_t height, bool softens);
  SDL_GPURenderPass* begin(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, const StagePlace& at, bool fresh);
  void make_second_picture(SDL_GPUCommandBuffer* commands);

  SDL_GPUDevice* device_;
  SDL_GPUGraphicsPipeline* pipelines_[4] = {};   // by ui::Mask
  SDL_GPUGraphicsPipeline* blur_ = nullptr;      // one step of ui/blur.h
  SDL_GPUSampler *sampler_ = nullptr, *round_ = nullptr;   // round_: beyond an edge comes the other side
  Texture white_{};                              // for plain colours
  bool takes_bc3_ = false;                       // many phones are said not to: then pictures are unpacked for the card
  std::map<std::weak_ptr<const ui::Image>, Texture, std::owner_less<>> pictures_;
  size_t picture_bytes_ = 0;
  SDL_GPUCommandBuffer* uploads_ = nullptr;      // open while pictures are being brought
  size_t waiting_ = 0;                           // bytes in it
  SDL_GPUTextureFormat mask_format_;
  SDL_GPUTexture* mask_ = nullptr;
  uint32_t width_ = 0, height_ = 0;              // of the mask and the pictures below
  SDL_GPUTextureFormat format_;
  // For a list that blurs: what is drawn (it must be read, a window's own picture cannot be), and the second picture with its copy.
  SDL_GPUTexture *window_ = nullptr, *second_[2] = {};
  std::vector<ui::Vertex> corners_;
  SDL_GPUBuffer* corner_buffer_ = nullptr;
  SDL_GPUTransferBuffer* corner_upload_ = nullptr;
  uint32_t corner_room_ = 0;                     // bytes
};

// The same picture without a window, as rows of RGBA: for a file, and for the comparison with the software drawer.
std::vector<uint8_t> menu_picture(SDL_GPUDevice* device, const ui::DrawList& list, uint32_t width, uint32_t height, const MenuRenderer::Below& below = {});

}  // namespace pes::platform
