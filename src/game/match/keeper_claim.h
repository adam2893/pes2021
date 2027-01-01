// Whether a goalkeeper goes for the ball himself, so that his side leaves it to him: his team-mates then do not count as being in his way, and what he has decided goes
// before what his side's tactics want of him. Settled for a side once in each frame, after everybody has decided; the players know it in the next one.
// Source: PES2021.exe 1.01.00, 0x1404FC4D0, compared with the original function run in the emulation oracle (keeper_claim_check.py).
#pragma once

#include <cstdint>

#include "match/player_move.h"

namespace pes::match {

struct KeeperClaimView {
  int32_t keeper = kNoPlayer;                // of this side
  int32_t phase = 1;                         // MatchBoard::phase
  int32_t first = kNoPlayer;                 // NextPlay::first of his side,
  int32_t first_there = kNoPlayer;           // who is at the ball first of it (MatchBoard::arrivals),
  bool side_has = false;                     // and whether it has the ball (BallHistory::side)
  int32_t owner = kNoPlayer;
  int32_t work = 0;                          // KeeperTask, as he decided on it in the frame before,
  bool weighed = false;                      // with KeeperDecision::weighed
  int32_t action = 0, clip = 0, played = 0, touch = 0;   // what he is in: PlayerAction::kind, its movement, the frames shown of it and the one with its touch
};

bool claims_ball(bool claims, const KeeperClaimView& v);   // `claims`: what it was

}  // namespace pes::match
