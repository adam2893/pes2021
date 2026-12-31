// What a menu screen draws, in order, for any renderer: triangles with one picture, one colour rule and one mask rule.
// Every draw of the original's menus follows this model (captures of 2026-12-28, FINDINGS):
//   colour = picture x vertex colour x mul + add, blended by alpha over what is there; mul and add are n/127.
// Nothing here knows a renderer. Pictures have straight alpha and are shared by identity.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace pes::ui {

struct Image {
  enum class Form : uint8_t { rgba, bc3 };   // rows of pixels, or BC3 blocks as the game's files hold most pictures: a quarter of the size
  int width = 0, height = 0;                 // of BC3: multiples of 4
  std::vector<uint8_t> bytes;
  std::string name;                          // where it comes from, for reports
  Form form = Form::rgba;
};
std::vector<uint8_t> pixels(const Image& i);   // rows of RGBA, whatever the form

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
  bool softens = false;                 // shows, blurred, what has been drawn so far (ui/blur.h); without picture and mask
  std::string node;                     // the named layout element it belongs to
};
using DrawList = std::vector<Draw>;

inline float whole_step(double strength) { return float(std::trunc(std::clamp(strength, 0.0, 1.0) * 127 + 1e-6) / 127); }   // the n/127 below it

}  // namespace pes::ui
