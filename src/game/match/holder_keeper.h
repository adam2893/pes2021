// What a goalkeeper with the ball at his feet can do with it: four of the units (holder_answer.h). With the ball in his hands he does not decide here (is_ball_man).
// Source: PES2021.exe 1.01.00, 0x142132B40 (clears), 0x142132E20 with 0x1421334D0 (dribbles), 0x1421333F0 with 0x142132660 (passes), 0x142133120 with 0x142132020 (passes long). The names of the
// units are those of the original's classes, the others are probable.
// fidelity: exact against the original functions in a recorded match with the situation changed at random (holder_live.py, who=keeper).
#pragma once

#include "match/attack_image.h"
#include "match/holder_answer.h"

namespace pes::match {

// What one of the units from keeper_clears to keeper_passes_long answers. `long_to`: whom he has found for a long pass in a frame before, and stays with.
HolderAnswer keeper_answer(HolderUnit unit, int32_t& long_to, const HolderView& view);

}  // namespace pes::match
