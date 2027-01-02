#include "match/free_rooms.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr int32_t kAlong = 30, kAcross = 20;
constexpr size_t kMostOfCell = 20, kMostRooms = 600;

// The cells of one direction.
struct Cells {
  float half = 0;
  int32_t count = 1;
  float size() const { return (half + half) / static_cast<float>(count); }
  int32_t of(float v) const {
    const float from_edge = v + half;
    if (0.0f > from_edge) return 0;
    return std::min(count - 1, static_cast<int32_t>(from_edge / size()) & 255);
  }
  float edge(int32_t n) const { return static_cast<float>(n) * size() - half; }
};
Cells along(const PitchMeasures& m) { return {m.goal.line, kAlong}; }
Cells across(const PitchMeasures& m) { return {m.half_width, kAcross}; }

struct Size { int32_t width = 0, length = 0; };   // in cells

}  // namespace

RoomCells room_cells(const PitchView& pitch, const PitchMeasures& measures, float line, float other_line, float rate) {
  RoomCells out;
  const auto soon = static_cast<float>(static_cast<int32_t>(rate * 0.2f + 0.5f));
  for (size_t p = 0; p < out.cell.size(); ++p) {
    const PitchPlayer& he = pitch.players[p];
    if (he.takes_part) out.cell[p] = across(measures).of(soon * he.velocity.z + he.position.z) + kAcross * along(measures).of(soon * he.velocity.x + he.position.x);
  }
  out.from = line, out.to = other_line;
  return out;
}

std::vector<FreeRoom> free_rooms(const RoomCells& cells, const PitchMeasures& measures) {
  const Cells length = along(measures), width = across(measures);
  std::array<bool, kAlong * kAcross> taken{};
  for (const int32_t cell : cells.cell)
    if (cell >= 0) taken[static_cast<size_t>(cell)] = true;
  const float least = std::min(cells.from, cells.to), most = cells.to <= cells.from ? cells.from : cells.to;
  const int32_t first = length.of(least), last = length.of(most);

  // The largest rectangles that end with each column, by how far back every row is free. Each is kept with the cell where it begins; one that holds another takes its place.
  std::array<std::vector<Size>, kAlong * kAcross> begins;
  struct Step { int32_t row = 0, before = 0; };    // from this row on it is free farther back than `before`
  std::vector<Step> steps;
  std::array<int32_t, kAcross + 1> free{};
  for (int32_t column = first; column != last + 1; ++column) {
    int32_t now = 0;
    for (int32_t row = 0; row <= kAcross; ++row) {
      auto& back = free[static_cast<size_t>(row)];
      if (row < kAcross) back = taken[static_cast<size_t>(row + kAcross * column)] ? 0 : back + 1;
      if (back == now) continue;
      if (back > now) {
        steps.push_back({row, now}), now = back;
        continue;
      }
      Step step;
      do {
        step = steps.back(), steps.pop_back();
        const Size room{row - step.row, now};
        if (room.width != 0 && now != 0) {
          std::vector<Size>& here = begins[static_cast<size_t>(step.row + kAcross * (column - now + 1))];
          const auto smaller = std::ranges::find_if(here, [&](const Size& s) { return s.length <= room.length && s.width <= room.width; });
          if (smaller != here.end()) *smaller = room;
          else if (here.size() < kMostOfCell) here.push_back(room);
        }
        now = step.before;
      } while (back < step.before);
      now = back;
      if (back != 0) steps.push_back(step);
    }
  }

  std::vector<FreeRoom> out;
  for (int32_t column = first; column != last; ++column) {
    for (int32_t row = 0; row < kAcross; ++row) {
      for (const Size& s : begins[static_cast<size_t>(row + kAcross * column)]) {
        const float x = length.edge(column), x_end = length.edge(column + s.length), z = width.edge(row), z_end = width.edge(row + s.width);
        FreeRoom room{{(x_end - x) * 0.5f + x, 0.0f, (z_end - z) * 0.5f + z}, std::fabs(x - x_end), std::fabs(z - z_end)};
        const float end = room.length * 0.5f + room.middle.x, begin = room.middle.x - room.length * 0.5f;
        if (end > most) room.middle.x -= end - most, room.length -= end - most;
        if (least > begin) room.middle.x += least - begin, room.length -= least - begin;
        if (out.size() < kMostRooms) out.push_back(room);
      }
    }
  }
  return out;
}

}  // namespace pes::match
