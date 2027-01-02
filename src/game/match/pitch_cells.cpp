#include "match/pitch_cells.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "match/pitch_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr float kReach = 4.0f;                         // metres around a man in which he leaves less room
}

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

CellMen PitchCells::men(const PitchView& view, const KeptDistances& kept, float rate) const {
  constexpr int kMen = 11;
  std::array<std::array<int32_t, 11>, 2> near;                       // whoever is not on the pitch stands at the end
  for (size_t side = 0; side < 2; ++side) {
    std::iota(near[side].begin(), near[side].end(), kMen * static_cast<int32_t>(side));
    std::ranges::stable_sort(near[side], {}, [&](int32_t p) { return kept.squared[static_cast<size_t>(p)]; });
  }
  CellMen out;
  std::array<size_t, 2> count{};
  std::array<int32_t, 2> last{-1, -1};
  const auto add = [&](size_t side, int32_t p) {
    const PitchPlayer& he = view.players[static_cast<size_t>(p)];
    const Vec3 soon = plus(he.position, static_cast<float>(static_cast<int32_t>(rate * 0.2f + 0.5f)), he.velocity);
    // The farther from the ball, the more cells are looked at. Without effect but for the last digits of their places, which are added up from the first one.
    const float far = std::max(kReach, kept.metres(p) * 16.0f / 65.0f);
    const CellMen::Man man{row(soon.z) * kAlong + column(soon.x), (far + far) * 0.5f, 1};
    if (last[side] == p) ++out.sides[side][count[side] - 1].times;
    else out.sides[side][count[side]++] = man;
    last[side] = p;
  };
  // Of the next man of each side the farther one comes first. A fault of the original: once all of one side have had their turn, the one of the other side who is next comes again and again, and those
  // behind him, who are the nearest to the ball, never.
  std::array<int, 2> done{};
  std::array<int32_t, 2> next{};
  const auto plays = [&](int32_t p) { return view.players[static_cast<size_t>(p)].takes_part; };
  for (int turn = 0; turn < 2 * kMen; ++turn) {
    size_t side = done[0] >= kMen ? 1 : 0;
    if (done[0] < kMen && done[1] < kMen) {
      for (size_t n = 0; n < 2; ++n) next[n] = near[n][static_cast<size_t>(kMen - 1 - done[n])];
      const bool first = plays(next[0]), second = plays(next[1]);
      if (!second) side = 0, ++done[1];
      else if (!first) side = 1, ++done[0];
      else side = kept.squared[static_cast<size_t>(next[0])] <= kept.squared[static_cast<size_t>(next[1])] ? 1 : 0;
      ++done[side];
    }
    if (plays(next[side])) add(side, next[side]);
  }
  return out;
}

void PitchCells::fill(const CellMen& men, size_t side) {
  room.fill(255);
  for (const auto& [cell_of, reach, times] : men.sides[side]) {
    if (cell_of < 0) continue;
    const Vec3 at = centre(cell_of);                                 // he counts from the middle of his cell
    const int first = column(at.x - reach), last = column(at.x + reach), first_row = row(at.z - reach), last_row = row(at.z + reach);
    Vec3 start = centre(first_row * kAlong + first);
    for (int r = first_row; r <= last_row; ++r, start.z += across) {
      float x = start.x;
      for (int c = first; c <= last; ++c, x += along) {
        const float squared = square(at.x - x) + square(at.z - start.z);
        uint8_t& cell = room[static_cast<size_t>(r * kAlong + c)];
        if (!(squared < kReach * kReach)) continue;
        const float takes = (kReach - std::sqrt(squared)) * 100.0f * 0.25f;
        for (int32_t n = 0; n < times; ++n)
          if (const auto now = static_cast<float>(cell == 255 ? 100 : cell); now > 0.0f) cell = static_cast<uint8_t>(std::max(0.0f, now - takes));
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

Cells PitchCells::on_way(const Vec3& from, const Vec3& to) const {
  int r = row(from.z), c = column(from.x);
  const int last_r = row(to.z), last_c = column(to.x), down = last_r < r ? -1 : 1, right = last_c < c ? -1 : 1, rows = std::abs(last_r - r), columns = std::abs(last_c - c);
  // A line that leaves its first row or column only once does so in the middle.
  const int times = (rows == 1 && columns >= 4) || (columns == 1 && rows >= 4) ? std::max(rows, columns) / 2 : 2;
  Cells out;
  const auto keep = [&] { out.push_back(static_cast<int16_t>(r * kAlong + c)); };
  const auto draw = [&](int& along, int end, int step, int& aside, int aside_end, int aside_step, int far, int wide) {
    int over = wide * times * times - far * times;
    while (along != end) {
      if (aside != aside_end && over >= 0) aside += aside_step, over -= far * times;
      along += step, over += wide * times;
      keep();
    }
  };
  keep();
  if (rows <= columns) draw(c, last_c, right, r, last_r, down, columns, rows);
  else draw(r, last_r, down, c, last_c, right, rows, columns);
  return out;
}

Cells without(const Cells& cells, const Cells& those) {
  Cells out;
  for (const int16_t cell : cells)
    if (std::ranges::find(those, cell) == those.end()) out.push_back(cell);
  return out;
}

}  // namespace pes::match
