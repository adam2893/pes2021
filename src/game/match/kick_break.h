// Whether somebody else spoils a kick that is under way: the kicker gives it up, or he swings past the ball and stumbles on. Asked in every frame in which
// the kick just goes on; not during a run-up, nor when another movement has just taken over.
// Source: PES2021.exe 1.01.00, 0x140718950, called at 0x14071B986.
// fidelity: exact against the original function in made-up situations (kick_break_check.py).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/contact_memory.h"
#include "match/player_kick.h"

namespace pes::match {

// Somebody on the pitch, as the last frame left him; beside what MoveNeighbour tells.
struct KickSpoiler {
  int32_t frame = 0, touch = 0;   // of his clip; `touch`: where he touches the ball, 0: nowhere
  int32_t limb = 19;              // with which he does
  bool in_hands = false;          // he has the ball in his hands
  bool too_late = false;          // he has let the ball go, or his movement does not reach it
  Vec3 aim;                       // of a tackle or a slide: where he means to meet the ball
  Vec3 left_foot, right_foot;
};

// What the kick alone does not know.
struct KickSpoilers {
  std::array<KickSpoiler, 22> players;
  ContactMemory contact;          // the kicker's
  float to_other = 0;             // the direction to the one he met last
  int32_t limb = 19;              // of the kicker, that is to meet the ball,
  std::optional<Vec3> limb_at;    // and where it is
  Vec3 pelvis;
  bool in_the_air = false;        // PlayerAction::in_the_air
};

struct KickBreakSituation {
  const MoveSituation& around;
  const KickMemory& kick;
  const PlayerMovement& motion;
  const KickSpoilers& others;
  int32_t touch = 0;              // frame of his clip in which he meets the ball
  bool has_movement = true;       // the table of kicks has a clip for what he does
};

enum class KickBreak : int32_t { none, gives_up, misses };
KickBreak kick_break(const KickBreakSituation& situation);

}  // namespace pes::match
