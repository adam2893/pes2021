// Draws a DrawList into a picture without a graphics card: the reference a real renderer is compared with.
#pragma once
#include <vector>

#include "ui/draw_list.h"

namespace pes::ui {

struct Canvas {
  int width = 0, height = 0;
  float left = 0, top = 0;   // where the stage begins; beside it nothing is drawn
  std::vector<float> rgba;   // straight alpha, 0..1; starts transparent
  Canvas(int w, int h) : width(w), height(h), rgba(size_t(w) * h * 4) {}
  std::vector<uint8_t> rgba8() const;
};

// Pixel centres, bilinear texture filter clamped at the picture's edge; `scale` = canvas pixels per stage pixel.
void rasterise(const DrawList& list, Canvas& canvas, float scale = 1);

}  // namespace pes::ui
