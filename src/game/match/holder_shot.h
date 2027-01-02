// Whether the man with the ball could shoot, how, and at what.
// Source: PES2021.exe 1.01.00, 0x142121920 (the unit "Shoot") with 0x14211F090 (at which corner), 0x14211FE20 and 0x142120E60 (whether, from straight before the goal and from the side), 0x14211FBF0 with 0x14211F930
// (round the keeper) and 0x142120BD0 (over him); the names are probable.
// fidelity: exact against the original functions in a recorded match with the situation changed at random (holder_live.py). In three special kinds of match (numbers 3, 9 and 10) the original does not let anybody shoot
// from more than 20 m; those kinds do not exist here yet.
#pragma once

#include "match/holder_answer.h"

namespace pes::match {

struct AttackImage;
struct HolderView;

HolderAnswer shot(const HolderView& view, const AttackImage& image);

}  // namespace pes::match
