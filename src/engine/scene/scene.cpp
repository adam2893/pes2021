#include "scene/scene.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace pes::scene {

Picture Surface::base() const {
  for (const char* role : {"Base_Tex_SRGB", "Base_Tex_2_SRGB", "Base_Tex_SRGB_1", "Base_Tex_LIN", "Mask_Tex_LIN"}) if (auto p = picture(role)) return p;  // turf, boards, glass, lamps
  return nullptr;
}

void Surface::set(std::string_view name, const fmdl::Float4& value) {
  for (fmdl::Parameter& p : material.parameters) if (p.name == name) { p.value = value; return; }
  material.parameters.push_back({std::string(name), value});
}

Affine affine(const anim::Rotation& r, const Point& at) {
  return {{{1 - 2 * (r.y * r.y + r.z * r.z), 2 * (r.x * r.y - r.z * r.w), 2 * (r.x * r.z + r.y * r.w), at.x},
           {2 * (r.x * r.y + r.z * r.w), 1 - 2 * (r.x * r.x + r.z * r.z), 2 * (r.y * r.z - r.x * r.w), at.y},
           {2 * (r.x * r.z - r.y * r.w), 2 * (r.y * r.z + r.x * r.w), 1 - 2 * (r.x * r.x + r.y * r.y), at.z}}};
}

Affine after(const Affine& a, const Affine& b) {
  Affine out{};
  for (size_t i = 0; i < 3; ++i)
    for (size_t k = 0; k < 4; ++k) out[i][k] = a[i][0] * b[0][k] + a[i][1] * b[1][k] + a[i][2] * b[2][k] + (k == 3 ? a[i][3] : 0.0f);
  return out;
}

Affine inverse(const Affine& a) {
  Affine out{};
  for (size_t i = 0; i < 3; ++i) {
    for (size_t k = 0; k < 3; ++k) out[i][k] = a[k][i];
    out[i][3] = -(a[0][i] * a[0][3] + a[1][i] * a[1][3] + a[2][i] * a[2][3]);
  }
  return out;
}

Point moved(const Affine& a, const Point& p) {
  return {a[0][0] * p.x + a[0][1] * p.y + a[0][2] * p.z + a[0][3], a[1][0] * p.x + a[1][1] * p.y + a[1][2] * p.z + a[1][3], a[2][0] * p.x + a[2][1] * p.y + a[2][2] * p.z + a[2][3]};
}

anim::Rotation rotation_of(const Affine& a) {
  // The largest of the four parts is taken from the diagonal, the others from it.
  const float w = 1 + a[0][0] + a[1][1] + a[2][2], x = 1 + a[0][0] - a[1][1] - a[2][2], y = 1 - a[0][0] + a[1][1] - a[2][2], z = 1 - a[0][0] - a[1][1] + a[2][2];
  anim::Rotation r;
  if (w >= x && w >= y && w >= z) r = {a[2][1] - a[1][2], a[0][2] - a[2][0], a[1][0] - a[0][1], w};
  else if (x >= y && x >= z) r = {x, a[0][1] + a[1][0], a[0][2] + a[2][0], a[2][1] - a[1][2]};
  else if (y >= z) r = {a[0][1] + a[1][0], y, a[1][2] + a[2][1], a[0][2] - a[2][0]};
  else r = {a[0][2] + a[2][0], a[1][2] + a[2][1], z, a[1][0] - a[0][1]};
  const float length = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w);
  return {r.x / length, r.y / length, r.z / length, r.w / length};
}

anim::Rotation between(const anim::Rotation& a, const anim::Rotation& b, float share) {
  float cosine = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
  const float side = cosine < 0 ? -1.0f : 1.0f;
  cosine = std::min(cosine * side, 1.0f);
  const float angle = std::acos(cosine), sine = std::sin(angle);
  const float p = sine > 1e-4f ? std::sin((1 - share) * angle) / sine : 1 - share, q = side * (sine > 1e-4f ? std::sin(share * angle) / sine : share);
  return {a.x * p + b.x * q, a.y * p + b.y * q, a.z * p + b.z * q, a.w * p + b.w * q};
}

std::vector<Box> boxes_of(const Model& model, const Part& part) {
  constexpr float kFar = std::numeric_limits<float>::max();
  const Point most{kFar, kFar, kFar}, least{-kFar, -kFar, -kFar};
  std::vector<std::pair<Point, Point>> ends(std::max<size_t>(1, part.bones.size()), {most, least});
  for (uint32_t i = part.first; i < part.first + part.count; ++i) {
    const fmdl::Vertex& v = model.vertices[model.indices[i]];
    for (size_t k = 0; k < 4; ++k) {
      if (k > 0 && (part.bones.empty() || !v.weights[k])) continue;
      auto& [low, high] = ends[part.bones.empty() ? 0 : v.bones[k]];
      low = {std::min(low.x, v.at[0]), std::min(low.y, v.at[1]), std::min(low.z, v.at[2])};
      high = {std::max(high.x, v.at[0]), std::max(high.y, v.at[1]), std::max(high.z, v.at[2])};
    }
  }
  constexpr float kSlack = 0.02f;  // for what rounding moves
  std::vector<Box> boxes;
  for (const auto& [low, high] : ends)
    boxes.push_back(low.x > high.x ? Box{{}, {-1, -1, -1}} : Box{{(low.x + high.x) / 2, (low.y + high.y) / 2, (low.z + high.z) / 2}, {(high.x - low.x) / 2 + kSlack, (high.y - low.y) / 2 + kSlack, (high.z - low.z) / 2 + kSlack}});
  return boxes;
}

bool may_be_seen(std::span<const Box> boxes, const Part& part, const std::vector<Affine>& bones, std::span<const std::array<float, 4>> sides) {
  return std::ranges::all_of(sides, [&](const std::array<float, 4>& side) {
    for (size_t i = 0; i < boxes.size(); ++i) {
      const Box& b = boxes[i];
      if (b.half.x < 0) continue;  // a bone that moves nothing here
      const Affine& m = bones[part.bones.empty() ? 0 : part.bones[i]];
      const auto along = [&](size_t n) { return side[0] * m[0][n] + side[1] * m[1][n] + side[2] * m[2][n]; };
      const float x = along(0), y = along(1), z = along(2);
      if (x * b.middle.x + y * b.middle.y + z * b.middle.z + along(3) + side[3] + std::abs(x) * b.half.x + std::abs(y) * b.half.y + std::abs(z) * b.half.z >= 0) return true;
    }
    return false;
  });
}

}  // namespace pes::scene
