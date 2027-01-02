#include "scene/scene.h"

#include <algorithm>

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

}  // namespace pes::scene
