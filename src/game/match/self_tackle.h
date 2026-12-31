// Whether a player tackles without being told to: he who holds the button to press, or runs with his stick at an opponent, and every player of the computer, as soon as the ball is within reach.
// Source: PES2021.exe 1.01.00, 0x14096F870 with 0x140970E40 (whether), 0x14096FDA0 (how the two stand to each other and to the ball), 0x14096F9A0 (beside an opponent who runs to the ball), 0x140971450
// (better to wait) and 0x1409F9600 (he may as well just take it); the order 0x140971990.
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations. Not ported: that a player with a booking is never bold (cards come with the referee, slice E).
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

#include "match/match_board.h"
#include "match/slide_aim.h"
#include "match/tackle_choice.h"
#include "match/trap_choice.h"

namespace pes::match {

struct SelfTackleSituation {
  const MatchBoard& board;
  const TackleConstants& tackling;
  const TrapConstants& trapping;
  int32_t player = 0;
  int32_t opponent = kNoPlayer;              // who has the ball, or is at it (is_at_ball)
  bool steered = false;                      // by a user
  bool may_begin = false;                    // his action lets him
  int32_t pace = 0;                          // how fast his last order sent him, 0 to 4
  int32_t aggressive = 0;                    // as TackleSituation::aggressive
  Vec3 goes, opponent_goes;                  // the steps that others count on, less what pushed them
  int32_t opponent_ball_use = 13;            // MoveNeighbour::ball_use
  float ball_way = 0;                        // direction of its flight
  float side = 1;                            // where his team attacks: 1 or -1
  std::array<int32_t, 2> goalkeepers{kNoPlayer, kNoPlayer};
  int32_t touch_kind = 0, touched_by = kNoPlayer, since_touch = 0;   // the newest touch of the ball
  struct { int32_t now = kNoPlayer, before = kNoPlayer, frames = 0; } had;   // the two newest of BallHistory::runs: whose the ball is or nobody's, since when, and whose it was before
  bool keeper_holds = false;                 // a goalkeeper has it, in his hands
  std::array<int32_t, 3> soonest{17, 17, 17};   // match frames to a tackle, by the class of its distance (soonest_tackle)
  int32_t soonest_trap = 17;                 // and until he could take the ball (TrapRules::soonest)
  MeetingPlace meets;                        // meeting_with_ball after soonest[0]
};
struct SelfTackle {
  int32_t kind = 0;                          // TackleSituation::kind of the order
  Vec3 aim;
};
// `reaches(kind, aim)`: whether a movement of the kinds that such an order allows brings him to the ball (tackle_out_of_pressing).
std::optional<SelfTackle> tackles_by_himself(const SelfTackleSituation& situation, const std::function<bool(int32_t kind, const Vec3& aim)>& reaches);

// 0x1409F9600: whether he could get hold of the opponent's ball without a tackle, when it comes to that. Of the situation it looks at the board, the constants, `player`, `opponent`,
// `opponent_ball_use` and `soonest_trap`.
bool takes_without_tackle(const SelfTackleSituation& situation);

}  // namespace pes::match
