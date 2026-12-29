// What a player who decides looks at: who stands where and does what, and who can have the ball first. The original keeps it for all in one place, filled at the beginning of a frame.
// Source: PES2021.exe 1.01.00, 0x140457070 (fills it) and the records of the players that it is read together with.
#pragma once

#include <array>
#include <cstdint>

#include "match/ball_path.h"
#include "match/pitch_math.h"
#include "match/pitch_measures.h"

namespace pes::match {

constexpr bool is_player(int32_t player) { return player >= 0 && player < 22; }
constexpr int32_t side_of(int32_t player) { return player >= 11 ? 1 : 0; }

struct BoardPlayer {
  Vec3 place, step;                // now; of the last frame
  Vec3 aim;                        // the last point of the way that he is sent
  int32_t action = 0, clip = 0;    // kind of what he does, and its movement
  int32_t played = 0, touch = 0;   // match frames of it: now, and at its touch (0: it has none)
  int32_t work = 0;                // his decision of the last frame, the original's numbers (KeeperTask names a goalkeeper's)

  bool before_touch() const { return played < touch; }
  int32_t rest() const { return touch > played ? touch - played : 0; }   // until its touch
};

struct Arrival {
  int32_t player = kNoPlayer;
  float frames = 0;                // until he can have the ball
};

struct MatchBoard {
  const BallPath& ball;
  const PitchMeasures& pitch;
  float rate = 54.0f;              // match frames in a second
  std::array<BoardPlayer, 22> players;
  std::array<std::array<Arrival, 11>, 2> arrivals;   // of each side, the first one first
  int32_t owner = kNoPlayer;         // who has the ball
  int32_t next = kNoPlayer;          // who is expected to play it next
  int32_t phase = 1;               // of the match, the original's numbers: 1 the ball is in play

  // Frames until he can have the ball; 0 for somebody who is on no list.
  float frames_of(int32_t player) const {
    if (is_player(player)) for (const Arrival& a : arrivals[static_cast<size_t>(side_of(player))]) if (a.player == player) return a.frames;
    return 0;
  }
};

}  // namespace pes::match
