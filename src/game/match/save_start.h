// How a goalkeeper carries out the save that he has chosen (save_choice.h): how fast the movement plays, how far he turns in it, and where that brings him.
// Source: PES2021.exe 1.01.00, 0x1407601D0 (the movement), 0x140759DC0 (turn and place), 0x140751FF0 (skill), 0x140752C10 (how fast he can).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations.
#pragma once

#include <cstdint>

#include "match/save_choice.h"

namespace pes::match {

// How good he is at this kind of save, 40 to 99. `manner`: SaveChoice::manner. 0x140751FF0
int32_t save_skill(const SaveSituation& s, int32_t manner);

struct SaveStart {
  int32_t clip = anim::kNoClip;
  bool mirrored = false;
  float play_speed = 1.0f;
  // Frames of the match.
  int32_t touch = 0;                  // from the beginning of the movement until his hands are at the ball
  int32_t whole = 0;                  // that and the step before it
  int32_t jumps_from = 0, lands = 0;  // from the beginning of the movement
  // Him at the touch.
  float turn = 0, facing_before = 0;  // how far he has turned by then, and from where
  Vec3 place;                         // on the pitch, as close to the wanted one as he gets. y: how much higher or lower his hands have to be than the movement has them
  Vec3 hands;                         // on the pitch
  Vec3 own_place;                     // where the movement alone would bring him
  Vec3 last_step;                     // of that frame, metres, in the axes he has at the beginning of the movement
  bool reaches = false;
  int32_t reason = 0;                 // why not: ReachResult::reason, or 8 too high or too low for him
};

// `c`: with a movement; the step before it is SaveChoice::step.
SaveStart start_save(const SaveSituation& s, const SaveChoice& c);

}  // namespace pes::match
