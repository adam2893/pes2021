// The short involuntary movement of a player with whom something has happened to the ball: he stumbles on after losing it, or an opponent has played it over his head or between his feet.
// Source: PES2021.exe 1.01.00, 0x140785420 (whether), 0x140783FF0 (which movement), 0x140784DF0 (he has just lost the ball).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (surprise_check.py).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/ball_reach.h"
#include "match/match_board.h"
#include "match/player_move.h"

namespace pes::match {

struct BallHistory;
struct MatchRandom;

constexpr int32_t kSurprise = 20;   // number of the action

struct SurpriseSituation {
  const MatchBoard& board;
  const anim::AnimationData& animation;
  const BallHistory& history;
  int32_t player = 0;
  ReachStart from;                              // how he stands now
  float kmh = 0;                                // of his last step
  float ball_way = 0;                           // direction of the ball's flight, MoveMatch::ball_way
  Vec3 recent_step;                             // the mean of his last five
  Vec3 left_foot, right_foot;                   // on the pitch
  const std::array<MoveOpponent, 11>& opponents;   // the nearest first
  int32_t reaction = 0;                         // match frames until he can react (reaction_time.h)
  struct Other {
    int32_t trap = 0;                           // the kind of trap that he is in
    int32_t trick = -1;                         // the number of his skill move
    Vec3 aim;                                   // where his tackle meets the ball
  };
  std::array<Other, 22> others{};
};

struct Surprise {
  enum Kind : int32_t { lost = 1, lobbed = 2, nutmegged = 3 } kind = lost;   // the ball knocked away from him, played over his head or between his feet
  int32_t row = 0, column = 9, clip = -1;       // of the clip table
  bool mirrored = false;
};

// He had the ball until a moment ago, his last touch was one of a dribble, and an opponent has knocked it away from him since.
bool just_lost_ball(const SurpriseSituation& situation);
// What an opponent does to him; `other`: who has the ball now, or whom he looks at. May take a random number.
std::optional<Surprise> choose_surprise(const SurpriseSituation& situation, int32_t other, MatchRandom& random);
// Whether it comes to it. `owner`: of the ball. Takes the same number.
bool is_surprised(const SurpriseSituation& situation, int32_t owner, MatchRandom& random);

}  // namespace pes::match
