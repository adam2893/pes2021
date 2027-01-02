#include "match/pitch_cells.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

PitchCells::PitchCells(const PitchMeasures& pitch) : half_length(pitch.goal.line), half_width(pitch.half_width) {
  along = (half_length + half_length) / static_cast<float>(kAlong);
  across = (half_width + half_width) / static_cast<float>(kAcross);
  room.fill(255);
}

int PitchCells::index(float v, float half, float size, int count) {
  const float from_edge = v + half;
  return 0.0f > from_edge ? 0 : std::min(static_cast<int>(from_edge / size), count - 1);
}

Vec3 PitchCells::centre(int cell) const {
  return {(static_cast<float>(cell % kAlong) * along + along * 0.5f) + -half_length, 0.0f, (static_cast<float>(cell / kAlong) * across + across * 0.5f) + -half_width};
}

void PitchCells::fill(const PitchView& view, const KeptDistances& kept, int side, float rate) {
  constexpr float kReach = 4.0f;
  room.fill(255);
  for (int32_t player = 11 * side; player < 11 * (side + 1); ++player) {
    const PitchPlayer& he = view.players[static_cast<size_t>(player)];
    if (!he.takes_part) continue;
    const Vec3 soon = plus(he.position, static_cast<float>(static_cast<int32_t>(rate * 0.2f + 0.5f)), he.velocity);
    const Vec3 at = centre(row(soon.z) * kAlong + column(soon.x));     // he counts from the middle of his cell
    // The farther from the ball, the more cells are looked at. Without effect but for the last digits of their places, which are added up from the first one.
    const float far = std::max(kReach, kept.metres(player) * 16.0f / 65.0f), reach = (far + far) * 0.5f;
    const int first = column(at.x - reach), last = column(at.x + reach), first_row = row(at.z - reach), last_row = row(at.z + reach);
    Vec3 start = centre(first_row * kAlong + first);
    for (int r = first_row; r <= last_row; ++r, start.z += across) {
      float x = start.x;
      for (int c = first; c <= last; ++c, x += along) {
        const float squared = square(at.x - x) + square(at.z - start.z);
        uint8_t& cell = room[static_cast<size_t>(r * kAlong + c)];
        const auto now = static_cast<float>(cell == 255 ? 100 : cell);
        if (squared < kReach * kReach && now > 0.0f) cell = static_cast<uint8_t>(std::max(0.0f, now - (kReach - std::sqrt(squared)) * 100.0f * 0.25f));
      }
    }
  }
}

Cells PitchCells::in_box(const Vec3& middle, float deep, float wide) const {
  Cells out;
  const float x = deep * 0.5f, z = wide * 0.5f;
  const int first = column(middle.x - x), last = column(middle.x + x);
  for (int r = row(middle.z - z), end = row(middle.z + z); r <= end; ++r)
    for (int c = first; c <= last; ++c) out.push_back(static_cast<int16_t>(r * kAlong + c));
  return out;
}

Cells PitchCells::in_ring(const Vec3& from, float near, float far, float way, float degrees, float least_x, float most_x) const {
  Cells out;
  const bool fan = degrees > 0.0f && degrees < 180.0f, ring = near >= 0.0f && far > near;
  if (!fan && !ring) return out;
  const int first = column(std::max(from.x - far, least_x)), last = column(std::min(from.x + far, most_x));
  for (int r = row(from.z - far), end = row(from.z + far); r <= end; ++r)
    for (int c = first; c <= last; ++c) {
      const int cell = r * kAlong + c;
      const Vec3 at = centre(cell);
      const float squared = square(from.z - at.z) + square(from.x - at.x);
      if (ring && !(near * near <= squared && squared <= far * far)) continue;
      if (fan && !(std::fabs(math::turn(way, direction(from, at))) <= degrees)) continue;
      out.push_back(static_cast<int16_t>(cell));
    }
  return out;
}

Cells PitchCells::with_room(const Cells& cells, int least) const {
  Cells out;
  for (const int16_t cell : cells)
    if (const int now = room[static_cast<size_t>(cell)]; (now == 255 ? 100 : now) >= least) out.push_back(cell);
  return out;
}

Cells without(const Cells& cells, const Cells& those) {
  Cells out;
  for (const int16_t cell : cells)
    if (std::ranges::find(those, cell) == those.end()) out.push_back(cell);
  return out;
}

}  // namespace pes::match
