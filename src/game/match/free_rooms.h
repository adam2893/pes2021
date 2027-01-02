// The free rooms of the pitch: the rectangles between the two offside lines in which nobody will be in a moment. Whoever runs without the ball looks for a place in one of them.
// Source: PES2021.exe 1.01.00, 0x140459CE0 (who stands on which cell) with 0x140A92FE0, 0x140A92FA0 and 0x140A92E90 (the cells), 0x140A79F00 (the rectangles) and 0x140A92ED0 (as places). The names are
// guesses.
// fidelity: exact against the original's list in a recorded match (runs_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "match/pitch_measures.h"
#include "match/pitch_view.h"

namespace pes::match {

// What the match keeps of it until it looks again, every fourth frame. Part of the match state: no padding.
struct RoomCells {
  std::array<int32_t, kPlayersOnPitch> cell{};   // on which cell of 30 along and 20 across the pitch each of them will be; -1: he is not on the pitch
  float from = 0, to = 0;                        // the two offside lines, as x
  RoomCells() { cell.fill(-1); }
};
struct FreeRoom {
  Vec3 middle;
  float length = 0, width = 0;                   // along the pitch and across it
};

// `lines`: the offside lines of both sides.
RoomCells room_cells(const PitchView& pitch, const PitchMeasures& measures, float line, float other_line, float rate);
std::vector<FreeRoom> free_rooms(const RoomCells& cells, const PitchMeasures& measures);

}  // namespace pes::match
