// From the decision of the man with the ball to kick it (HolderOrder) to the request of the kick, as a user's command makes one (kick_order.h): who gets the ball, where it goes, how hard.
// Source: PES2021.exe 1.01.00, the computer's side of the kinds of behaviour 18 to 25: 0x140974090 with 0x1405C6760 (short pass), 0x1409778B0 with 0x140976C10 (long pass), 0x14097A6D0
// (clearance), 0x140979170 (shot), 0x140981F40 (cross), 0x1409769B0 (through pass), and what they share, 0x140513BF0.
// fidelity: exact in open play for the short and the long pass, the clearance and the shot, as far as holder_live.py compares them (of=kick). Not ported: restarts. placeholder (PH-15, `missing`):
// where a cross and a through pass go (0x140981970, 0x1409760F0); they go to the place of the one who gets them, like a long and a short pass.
#pragma once

#include <optional>

#include "match/kick_situation.h"

namespace pes::match {

struct HolderOrder;
struct HolderSight;

struct HolderKick {
  KickOrder order;
  bool missing = false;            // the original would do something here that is not ported
};
// Nothing: the order is none to kick, or nobody gets the pass.
std::optional<HolderKick> kick_of(const HolderOrder& order, const HolderSight& sight);

}  // namespace pes::match
