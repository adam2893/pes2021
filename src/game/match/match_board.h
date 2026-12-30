// What a player who decides looks at: who stands where and does what, and who can have the ball first. The original keeps it for all in one place, filled at the beginning of a frame.
// Source: PES2021.exe 1.01.00, 0x140457070 (fills it) and the records of the players that it is read together with.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/ball_path.h"
#include "match/body_height.h"
#include "match/pitch_math.h"
#include "match/pitch_measures.h"

namespace pes::match {

constexpr bool is_player(int32_t player) { return player >= 0 && player < 22; }
constexpr int32_t side_of(int32_t player) { return player >= 11 ? 1 : 0; }

struct BoardPlayer {
  Vec3 place, step;                // now; of the last frame
  Vec3 expected;                   // the step to come (expected_step)
  Vec3 aim;                        // the last point of the way that he is sent
  float facing = 0;
  int32_t gait = 0;                // as MoveNeighbour's
  int32_t action = 0, clip = 0;    // kind of what he does, and its movement
  int32_t row = -1;                // the kind's own number for how he does it
  int32_t played = 0, touch = 0;   // match frames of it: now, and at its touch (0: it has none)
  bool touched = false;            // it has met the ball
  bool lies = false;               // state 1 of action 21 (meaning probable)
  int32_t work = 0;                // his decision of the last frame, the original's numbers (KeeperTask names a goalkeeper's)
  int32_t height_cm = 180, jump = 40;

  bool before_touch() const { return played < touch; }
  int32_t rest() const { return touch > played ? touch - played : 0; }   // until its touch
  bool goes_for_ball() const { return work == 5; }
  // How high he gets to a ball with his head, metres. 0x140A4EB80 (parts 6 and 7)
  float reach() const {
    const auto tall = static_cast<float>(height_cm);
    return tall * 0.01f + (jump_height(tall, static_cast<uint8_t>(jump), kBallRadius * 0.5f) - tall / 100.0f);
  }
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
  Vec3 next_place;                 // and where
  int32_t phase = 1;               // of the match, the original's numbers: 1 the ball is in play
  int32_t frame = 0;               // of the match

  std::span<const BoardPlayer, 11> opponents_of(int32_t player) const { return std::span(players).subspan(side_of(player) == 0 ? 11 : 0).first<11>(); }
  const std::array<Arrival, 11>& others_of(int32_t player) const { return arrivals[static_cast<size_t>(1 - side_of(player))]; }   // the opponents', the first one first
  // Frames until he can have the ball; 0 for somebody who is on no list.
  float frames_of(int32_t player) const {
    if (is_player(player)) for (const Arrival& a : arrivals[static_cast<size_t>(side_of(player))]) if (a.player == player) return a.frames;
    return 0;
  }
};

struct MatchState;
struct MoveMatch;
struct PlayerSetting;
struct PlayerTraits;
// The board at the beginning of a frame. Somebody who does not play stands far away and never comes to the ball.
// shortcut: the times of arrival are those of next_play.h, `next` is the owner of the ball if it has one, and what a player has touched is told by the last touch alone. The original works out
// how each player turns, starts and has to reach the ball (0x140677700, slice D).
MatchBoard board_of(const MatchState& state, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting);

}  // namespace pes::match
