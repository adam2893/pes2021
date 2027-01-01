// What takes a goalkeeper out of the movement he is in after the touch, or while he lies and gets up: a loose ball near him, an opponent who comes at him or runs into him, and the
// post beside him. Each answers with the movement that takes over in this frame, or with none.
// Source: PES2021.exe 1.01.00, 0x140764AF0, 0x14075C320 and 0x140764FA0, called by 0x140757FB0, 0x14074DD30 and 0x1407706A0; the way round the post is part of 0x140757FB0.
// fidelity: exact against the original functions in made-up situations (save_rise_check.py), the way round the post by reading only.
#pragma once

#include <optional>

#include "match/contact_memory.h"
#include "match/player_move.h"
#include "match/save_order.h"

namespace pes::match {

struct RiseSituation {
  const MoveSituation& around;
  const PlayerMovement& motion;
  const ContactMemory& contact;
  SaveKind kind = SaveKind::catches;
  float seconds = 0;                 // of his movement that have played
  int32_t left = 0;                  // frames until it lets go of him
  float size = 1.0f;                 // height / 180 cm
  float to_other = 0;                // the direction to the one he met last
  Vec3 step;                         // his last one
  Vec3 target;                       // where he is to go
  Vec3 meets;                        // where he meant to have the ball
  int32_t reach = 0;                 // SaveClass::reach
  int32_t opponent_time = 0;         // frames until an opponent can be at the ball
  Vec3 pelvis_moved;                 // over the pitch in the last frame
  Vec3 belly, left_hand, right_hand, left_foot, right_foot;   // on the pitch
  int32_t gk_awareness = 40;           // the higher it is, the more often he reaches for the ball from the ground
  bool holds = false;                // the ball is in his hands
  bool turns = false;                // an even turn is under way
  bool changed = false;              // one of these rules has changed his way of getting up already, but for when_run_over,
  bool run_over = false;             // and that one has
};

struct Rise {
  std::optional<ClipStart> clip;     // none: he goes on as he was, but for the rest
  std::optional<BodyOrder::Spin> spin;
  std::optional<BodyOrder::Glide> glide;
  bool ends_spin = false;
  Vec3 shift;                        // moves him at once
};

std::optional<ClipStart> when_challenged(const RiseSituation& situation);
std::optional<ClipStart> when_run_over(const RiseSituation& situation);
Rise for_loose_ball(const RiseSituation& situation);
Rise round_the_post(const RiseSituation& situation);

}  // namespace pes::match
