// How long a player needs to a place: the rest of what he does now, the turn, the start, the way at his pace and, if he is to stand there, the stop.
// Source: PES2021.exe 1.01.00, 0x1406B9270 and 0x140707EE0 with 0x140705250, 0x140705BF0, 0x140705F50, 0x1407057F0, 0x140706350; in match frames 0x14210AA30.
// fidelity: exact against the original function run in the emulation oracle (reach_time_check.py). Not included: its finer search through the clips themselves (0x1407007B0, 0x140700970),
// which nothing seen so far switches on, and that it keeps the way to full speed of the last question of a frame for the next one, also when only that one looks elsewhere.
#pragma once

#include <cstdint>
#include <optional>

#include "match/match_state.h"
#include "match/player_move.h"

namespace pes::match {

struct ReachQuestion {
  Vec3 place;
  int32_t pace = 4;              // 1 walks to 4 sprints
  bool looks_elsewhere = false;  // MoveOrder::look_elsewhere: he does not turn into a run
  bool stops = false;            // he is to stand there,
  Vec3 then_faces;               // looking at this place
};
struct ReachTime {
  float seconds = 0.0f;
  bool on_the_way = false;       // he passes the place before he runs evenly, or has stopped
  int32_t frames(float rate) const { const auto whole = static_cast<int32_t>(rate * seconds); return whole < 0 ? 1 : whole; }   // of the match
};
// The player at the end of the last frame.
struct Reacher {
  const MoveSituation& around;
  const PlayerMovement& motion;
  Vec3 step;                     // his last one: mean_step(body, 1)
  Vec3 own_step;                 // the one the others count on (expected_step), without a push that is in it; 0x140A6C8F0
  int32_t touch = 0;             // of his action, the next one
  bool touched_last = false;     // the ball,
  int32_t since_touch = 0;       // match frames since somebody did
};
// shortcut: a push of another body stays in own_step, the state does not keep the last one; when pushes and the plans of several players meet.
Reacher reacher(const MatchState& state, const MoveSituation& around);

// Nothing for a place, or a player, far outside the pitch.
std::optional<ReachTime> time_to_reach(const Reacher& he, const ReachQuestion& question);

}  // namespace pes::match
