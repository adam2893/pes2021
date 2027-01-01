// To which side a kick goes round the opponents, when the player's command leaves it free.
// Source: PES2021.exe 1.01.00, 0x1406D9A90 with its rules 0x1406DDBF0, 0x1406DA680, 0x1406DA470 (0x1406DC770), 0x1406DA790, 0x1406DAB80, 0x1406DA580
// (0x1406DD0B0), 0x1406DA950 (0x1406DCD20) and 0x1406DAFA0.
// fidelity: exact against the original function run in the emulation oracle (src/tools/me/kick_bend_check.py).
#pragma once

#include "match/kick_situation.h"

namespace pes::match {

struct BendQuestion {
  Vec3 aim;
  KickWish wish = KickWish::none;
  bool cross = false, low_cross = false;
  int32_t receiver = 255;
};
// Needs KickView::pitch. `p`: his movement as it is now.
Bend kick_bend(const KickView& view, const PlayerMovement& p, const BendQuestion& kick);

}  // namespace pes::match
