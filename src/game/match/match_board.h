// What a player who decides looks at: who stands where and does what, and who can have the ball first. The original keeps it for all in one place, filled at the beginning of a frame.
// Source: PES2021.exe 1.01.00, 0x140457070 (fills it) and the records of the players that it is read together with.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/ball_path.h"
#include "match/body_height.h"
#include "match/kept_distances.h"
#include "match/pitch_math.h"
#include "match/pitch_measures.h"
#include "match/pitch_view.h"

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
  bool in_net = false;             // he has stopped himself at the net of a goal and still leans in it
  bool has_way = false;            // his last order sends him somewhere
  int32_t work = 0;                // his decision of the last frame, the original's numbers (KeeperTask names a goalkeeper's)
  int32_t height_cm = 180, jump = 40;
  Vec3 looks_at;                   // what he watches
  float way = 0, kmh = 0;          // the way he means to go (PlayerMovement::way), and how fast he went in the last frame
  float sent_way = 0;              // direction to where his decision sent him in the last frame
  // Of what he does with the ball, while he does something with it:
  bool gave_up = false;            // his kick was broken off
  int32_t limb = 19;               // the part of him that is to meet it, limb_at_ball(); 10 is his head
  float ball_way = 0;              // where it goes from there
  int32_t glides = 255;            // frames for which his step still glides to the touch, 0 in the last one; 255 without a glide, and rules that ask for "more than" count that too
  // Where he himself means to meet the ball (BallPlan): what he goes by, and his newest answer.
  Vec3 meets_ball, newest_meeting;
  int32_t soon = 0, meets_in = 0;   // until he can have it, and until he meets it at a sprint (BallPlan::frames)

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

inline constexpr int32_t kPenaltyRestart = 6;   // MatchBoard::Restart::kind

struct MatchBoard {
  const BallPath& ball;
  const PitchMeasures& pitch;
  float rate = 54.0f;              // match frames in a second
  std::array<BoardPlayer, 22> players;
  KeptDistances kept;
  std::array<std::array<Arrival, 11>, 2> arrivals;   // of each side, the first one first
  int32_t owner = kNoPlayer;         // who has the ball
  int32_t next = kNoPlayer;          // who is expected to have it next while nobody has it, NextPlay::expected
  Vec3 next_place;                 // where it is played next
  std::array<float, 2> last_line{};  // where the last man of each side but the goalkeeper stands, as x
  int32_t phase = 1;               // of the match, the original's numbers: 1 the ball is in play
  int32_t frame = 0;               // of the match
  struct Restart {
    int32_t kind = 0, side = 2;    // of the last one, or the one that the match is at; the side that has it
    int32_t taker = kNoPlayer;
  } restart;
  bool staged = false;             // MoveMatch::staged

  bool penalty_to_come() const { return staged || (phase == 3 && restart.kind == kPenaltyRestart); }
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
// The board at the beginning of a frame. Somebody who does not play stands far away and never comes to the ball.
// shortcut: what a player has touched is told by the last touch alone.
MatchBoard board_of(const MatchState& state, const MoveMatch& match, const PlayerSetting& setting);
// The lines of a side across the pitch. 0x14045BFE0, for the offside line 0x14045CF30.
// shortcut: his shoulders are not counted for the offside line (the original adds two points of the chest); needed with the offside rule of slice E.
TeamLines lines_of(const MatchState& state, const MoveMatch& match, size_t side, int32_t* at_offside_line = nullptr);   // and whose body is that line; 255: nobody's
// Somebody, of either side, stands within `half_width` metres of the way the ball comes to him, and gets up to it before it comes that far. 0x140A4FF30
bool somebody_between(const MatchBoard& board, int32_t player, float half_width);
// The three of a side nearest to the ball, the nearest first.
std::array<int32_t, 3> nearest_to_ball(const MatchBoard& board, int32_t side);

}  // namespace pes::match
