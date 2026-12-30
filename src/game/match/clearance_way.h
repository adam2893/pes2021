// Where to a player kicks the ball when he only wants it away: to a team mate far ahead of him, along a line, or simply where nobody stands.
// Source: PES2021.exe 1.01.00, 0x140979AC0, 0x142108630, and 0x14063CD90 for who stands in the way.
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (clearance_way_check.py).
#pragma once

#include "match/match_board.h"

namespace pes::match {

struct ClearanceView {
  const MatchBoard& board;
  int32_t player = kNoPlayer;
  int32_t goalkeeper = kNoPlayer;   // of his side
  float attack_side = 1;
  Vec3 from;                        // where he will kick the ball
  bool has_ball = false;
  // shortcut: a task that his team's plan gives (number 4 at +0xC698 of the original's player, meaning not established) narrows it; always false until slice D brings that plan.
  bool stays_ahead = false;
};
// Degrees, not wrapped.
float clearance_way(const ClearanceView& view);

}  // namespace pes::match
