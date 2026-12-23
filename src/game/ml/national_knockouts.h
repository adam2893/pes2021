// The knockout rounds of the national teams' final tournaments, filled when the last group match has been played: the World Cup (regulation 35
// after 34), the European (42 after 41), Asian (43 after 104) and American championships (45 after 44).
// Fidelity: see FINDINGS "S1c package B: the knockout rounds of the national tournaments".
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// The clubs of the knockout after the groups of regulation `groups`, in bracket order (ties are consecutive pairs): the first two of every
// group and, in the European and Asian tournaments, the best third-placed teams (0x141346180, 0x141345320, drawn by 0x14155A940, 0x141559F30
// and 0x14152D080). No draws. Empty for another regulation, or when the tables do not give the knockout's number of teams.
std::vector<uint32_t> national_knockout_entrants(const World& w, int groups);

}  // namespace pes::ml
