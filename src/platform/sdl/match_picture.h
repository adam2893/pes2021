// The match drawn with the original's models, as the background of an SDL_Renderer that puts its own words over it.
#pragma once
#include <SDL3/SDL.h>

#include <memory>
#include <string>

#include "match_scene.h"
#include "scene_renderer.h"

namespace pes::platform {

class MatchPicture {
 public:
  // `renderer`: one that SDL_CreateGPURenderer made. Throws std::runtime_error.
  MatchPicture(SDL_Renderer* renderer, const std::string& data_dir, const std::string& mods_dir, const std::string& ground = "st002");
  ~MatchPicture();
  MatchPicture(const MatchPicture&) = delete;
  MatchPicture& operator=(const MatchPicture&) = delete;

  // Fills the renderer's logical picture of `width` x `height` points at the window's own resolution.
  void draw(const Practice& practice, bool near, int width, int height);
  // A small mark above the head of a player of the picture last drawn, in the renderer's colour. Ours, not the original's.
  void mark(int player, int width, int height) const;

 private:
  SDL_Renderer* renderer_;
  SDL_GPUDevice* device_;
  MatchScene match_;
  SceneRenderer scenes_;
  SDL_GPUTexture* target_ = nullptr;
  SDL_Texture* shown_ = nullptr;  // the same picture, as the renderer knows it
  uint32_t width_ = 0, height_ = 0;
};

}  // namespace pes::platform
