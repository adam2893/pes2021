// The pitch as 104 by 68 cells of about a metre, each with how much room the men of one team leave there. Whoever runs into the box looks for his place in it.
// Source: PES2021.exe 1.01.00, 0x140459CE0 with 0x14045A080 and 0x140A77130 (filled once a frame, for both teams), 0x140A777A0, 0x140A77820, 0x140A77B80, 0x140A7C2A0, 0x140A781E0. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (run_into_box_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "match/kept_distances.h"
#include "match/pitch_measures.h"
#include "match/pitch_view.h"

namespace pes::match {

using Cells = std::vector<int16_t>;                   // row * kAlong + column

struct PitchCells {
  static constexpr int kAlong = 104, kAcross = 68;

  float half_length = 0, half_width = 0;
  float along = 0, across = 0;                        // the size of a cell
  std::array<uint8_t, kAlong * kAcross> room;         // percent; 255 where nobody is near

  explicit PitchCells(const PitchMeasures& pitch);
  // The men of a side, where they will be in a fifth of a second.
  void fill(const PitchView& view, const KeptDistances& kept, int side, float rate);

  int column(float x) const { return index(x, half_length, along, kAlong); }
  int row(float z) const { return index(z, half_width, across, kAcross); }
  Vec3 centre(int cell) const;
  // Every cell of a rectangle, and those whose middle lies so far from a place and within so many degrees of a direction (180: all around).
  Cells in_box(const Vec3& middle, float deep, float wide) const;     // `deep` along the pitch
  Cells in_ring(const Vec3& from, float near, float far, float way, float degrees, float least_x, float most_x) const;
  Cells with_room(const Cells& cells, int least) const;

 private:
  static int index(float v, float half, float size, int count);
};
Cells without(const Cells& cells, const Cells& those);

}  // namespace pes::match
