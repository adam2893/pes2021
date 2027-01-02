// In which directions the man with the ball has nobody of the other team close before him.
// Source: PES2021.exe 1.01.00, 0x14045D8B0 (every frame), 0x140A72180. The names are probable.
// fidelity: exact against the original's table in a recorded match (run_into_box_live.py).
#pragma once

#include <array>
#include <cstdint>

#include "match/pitch_view.h"

namespace pes::match {

// In steps of two degrees.
struct OpenWays {
  std::array<bool, 180> open{};
  bool at(float way) const { return open[way >= 1.0f ? static_cast<size_t>((way - 1.0f) * 0.5f) : 0]; }
};
// `by`: whoever has the ball, or is about to have it; `from`: the ball, or his own place while he has not got it.
OpenWays open_ways(const PitchView& pitch, int32_t by, const Vec3& from);

}  // namespace pes::match
