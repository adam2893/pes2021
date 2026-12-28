// What a menu screen draws, in order, for any renderer: triangles with one picture, one colour rule and one mask rule.
// Every draw of the original's menus follows this model (captures of 2026-12-28, FINDINGS):
//   colour = picture x vertex colour x mul + add, blended by alpha over what is there; mul and add are n/127.
// Nothing here knows a renderer; textures are plain straight-alpha RGBA pictures shared by identity.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pes::ui {

struct Image {
  int width = 0, height = 0;
  std::vector<uint8_t> rgba;   // straight alpha, row by row
  std::string name;            // where it comes from, for reports
};

struct Vertex {
  float x = 0, y = 0, u = 0, v = 0;   // stage pixels (1920 x 1080), texture 0..1
  uint8_t colour[4] = {255, 255, 255, 255};
};

enum class Mask : uint8_t {
  none,     // drawn as it is
  open,     // draws nothing visible; its area becomes the mask
  inside,   // drawn only where the mask is
  close,    // no vertices; the mask is gone
};

struct Draw {
  std::shared_ptr<const Image> image;   // none = plain colour
  std::vector<Vertex> vertices;         // three per triangle
  float mul[4] = {1, 1, 1, 1}, add[4] = {0, 0, 0, 0};
  Mask mask = Mask::none;
  std::string node;                     // the named layout element it belongs to
};
using DrawList = std::vector<Draw>;

}  // namespace pes::ui
