// The blur behind a panel (Draw::softens), as the original makes it (captures of 2026-12-28 to 2027-01-01, FINDINGS): what has been drawn so far goes, a little
// smaller, into the upper three quarters of a second picture of the screen's size; its lower quarter takes a copy of half the width and a third of that
// height, blurred across at the left, then down at the right; the panel shows that last one, stretched over the screen again.
// Numbers here for every drawer; how a picture is read and written is the drawer's own.
#pragma once
#include <array>
#include <vector>

#include "ui/draw_list.h"

namespace pes::ui {

struct BlurStep {
  bool of_screen;              // reads what has been drawn so far, otherwise the second picture as the step before left it
  float x, y, width, height;   // where it writes in the second picture, in stage pixels
  float u0, v0, u1, v1;        // what it reads
  float step_u, step_v;        // between the points of the blur; 0, 0 = one point only
};
inline constexpr BlurStep kBlurSteps[] = {
    {true, 0, 0, 1920, 810, 0, 0, 1, 1, 0, 0},   // the whole, for the edge
    {true, 14.4f, 6.075f, 1891.2f, 797.85f, 0, 0, 1, 1, 0, 0},
    {false, 0, 810, 960, 270, 0, 0, 1, 0.75f, 0.94f / 1920, 0},
    {false, 960, 810, 960, 270, 0, 0.75f, 0.5f, 1, 0, 0.94f / 3240},
};

// The point itself and five to each side: distance in steps, share of each. Beyond an edge the second picture goes on at its other side.
struct BlurPoint { float away, share; };
inline constexpr float kBlurOwnShare = 0.061436f;
inline constexpr BlurPoint kBlurPoints[] = {{1.5f, 0.120731f}, {3.5f, 0.111658f}, {5.5f, 0.097010f}, {7.5f, 0.079177f}, {9.5f, 0.060707f}};

inline std::array<Vertex, 6> corners(const BlurStep& s) {
  const Vertex a{s.x, s.y, s.u0, s.v0}, b{s.x + s.width, s.y, s.u1, s.v0}, c{s.x, s.y + s.height, s.u0, s.v1}, d{s.x + s.width, s.y + s.height, s.u1, s.v1};
  return {a, b, c, c, b, d};
}

// The panel's corners with the place in the second picture that each shows.
inline std::vector<Vertex> softened(std::vector<Vertex> panel) {
  for (Vertex& v : panel) v.u = v.x / 1920 * 0.4925f + 0.50375f, v.v = v.y / 1080 * 0.24625f + 0.751875f;
  return panel;
}

}  // namespace pes::ui
