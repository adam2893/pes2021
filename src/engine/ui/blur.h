// The blur behind a panel (Draw::softens), as the original makes it (captures of 2026-12-28 to 2027-01-01, FINDINGS): all of the window drawn so far goes, a little
// smaller, into the upper three quarters of a second picture of the window's size; its lower quarter takes a copy of half the width and a third of that
// height, blurred across at the left, then down at the right; the panel shows that last one, stretched over the window again.
// Numbers here for every drawer; how a picture is read and written is the drawer's own.
#pragma once
#include <array>
#include <vector>

#include "ui/draw_list.h"

namespace pes::ui {

struct BlurStep {
  bool of_screen;              // reads what has been drawn so far, otherwise the second picture as the step before left it
  float x, y, width, height;   // where it writes, in shares of the second picture
  float u0, v0, u1, v1;        // what it reads
  float across, down;          // between the points of the blur, in pixels of the window; 0, 0 = one point only
};
inline constexpr BlurStep kBlurSteps[] = {
    {true, 0, 0, 1, 0.75f, 0, 0, 1, 1, 0, 0},   // the whole, for the edge
    {true, 0.0075f, 0.005625f, 0.985f, 0.73875f, 0, 0, 1, 1, 0, 0},
    {false, 0, 0.75f, 0.5f, 0.25f, 0, 0, 1, 0.75f, 0.94f, 0},
    {false, 0.5f, 0.75f, 0.5f, 0.25f, 0, 0.75f, 0.5f, 1, 0, 0.94f / 3},
};

// The point itself and five to each side: distance in steps, share of each. Beyond an edge the second picture goes on at its other side.
struct BlurPoint { float away, share; };
inline constexpr float kBlurOwnShare = 0.061436f;
inline constexpr BlurPoint kBlurPoints[] = {{1.5f, 0.120731f}, {3.5f, 0.111658f}, {5.5f, 0.097010f}, {7.5f, 0.079177f}, {9.5f, 0.060707f}};

inline std::array<Vertex, 6> corners(const BlurStep& s, float width, float height) {   // of the second picture, in the units wanted
  const float x0 = s.x * width, y0 = s.y * height, x1 = (s.x + s.width) * width, y1 = (s.y + s.height) * height;
  const Vertex a{x0, y0, s.u0, s.v0}, b{x1, y0, s.u1, s.v0}, c{x0, y1, s.u0, s.v1}, d{x1, y1, s.u1, s.v1};
  return {a, b, c, c, b, d};
}

// The panel's corners with the place in the second picture that each shows. The stage stands in a window of `width` x `height` pixels at `left`, `top`.
inline std::vector<Vertex> softened(std::vector<Vertex> panel, float left, float top, float scale, float width, float height) {
  for (Vertex& v : panel) v.u = (left + v.x * scale) / width * 0.4925f + 0.50375f, v.v = (top + v.y * scale) / height * 0.24625f + 0.751875f;
  return panel;
}

}  // namespace pes::ui
