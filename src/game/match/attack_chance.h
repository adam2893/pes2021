// Whether it is a good moment for a team to go forward (team +42248). The runs into free rooms, and who of the rear joins them, ask for it. Once the moment is good it stays so for 48 frames.
// Source: PES2021.exe 1.01.00, 0x140581980 with 0x1405807D0, 0x140580A50, 0x140580980 and the nine questions behind it; the names are probable.
// fidelity: see the live check (attack_chance_live.py).
#pragma once

#include <array>
#include <cstdint>

#include "match/run_rules.h"

namespace pes::match {

// What it asks for beside the sight of the runs.
struct AttackSight {
  struct Touch {
    int32_t kind = 0, player = kNobodyInShape, frame = 0;
    Vec3 place;
  };
  float their_back = 0, their_midfield_home = 0;       // of the shape of the others: the back of the last row, as the team itself counts, and TeamShape::midfield_home
  bool first_has_ball = false;                         // as SpaceSight has it
  std::array<Touch, 2> touches;                        // the last ones of the ball, the newest first
};

// 0: no attack, 1: an attack, 2: a good moment of it. `frames`: how long that still lasts, part of the match state.
int32_t chance_to_attack(const RunSight& sight, const AttackSight& more, int32_t& frames);

}  // namespace pes::match
