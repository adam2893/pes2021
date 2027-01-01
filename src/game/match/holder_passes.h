// To whom the man with the ball would pass, and how: twelve of the units that look at what he can do. Each has its own idea of a good pass, and asks for other men, other ways and other room.
// Source: PES2021.exe 1.01.00, 0x14212ABA0 (before the goal), 0x142129110 (behind the defence), 0x14212A700 (forwards), 0x14212B8B0 (to the other side), 0x14212B520 (safely), 0x142129590
// (cross), 0x14212A2D0 (early cross), 0x14212AD40 (long), 0x14212AEB0 (one-two), 0x142129BE0 (high ball at once), 0x14212BB00 (special), 0x14212B9E0 (to the man of his plan), with the
// questions they share from 0x1421225E0 to 0x142128C10. The names of the units are those of the original's classes, the others are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (holder_live.py).
#pragma once

#include "match/attack_image.h"
#include "match/holder_answer.h"

namespace pes::match {

// What is left of the frames before.
struct PassMemory {
  int32_t long_to = kNobodyInShape;          // once he has found somebody for a long pass, he stays with him
  int32_t keeper_to = kNobodyInShape;        // the same of a goalkeeper (keeper_answer)
};
// What one of the units of passes answers. `unit`: from pass_before_goal to pass_to_target.
HolderAnswer pass(HolderUnit unit, PassMemory& memory, const HolderView& view, const AttackImage& image);

}  // namespace pes::match
