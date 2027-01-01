// How a player holds trunk, arms and legs beside what his clip shows: his own way to run and to dribble, how he runs on after a start or a turn, and the low, wide
// stance of one who watches an opponent. It moves his hips by up to 15 cm and his chest and hands by some, so contacts depend on it.
// Source: PES2021.exe 1.01.00, 0x1406F52C0 (which form a clip gets, and the wide stance), 0x1406F6450 (trunk), 0x1406F0660 and 0x1406F4E80 (left and right arm); its tables from 0x1425E3810 on.
// fidelity: exact for angles, wide stance and when they come and go (running_form_check.py); docs/me/slice-c.md, "Running form".
#pragma once

#include <cstdint>
#include <optional>

#include "formats/anim/bends.h"
#include "formats/anim/motion_info.h"
#include "match/limb_lead.h"
#include "match/pitch_math.h"

namespace pes::match {

// The player's own, from his data: one of five for the trunk, of ten for the arms. 0: as the clip has it.
struct RunningStyle {
  uint8_t trunk_with_ball = 0, arms_with_ball = 0, trunk = 0, arms = 0;
  bool left_footed = false;
  uint32_t number = 0;     // PlayerTraits::number: one player has a form of his own
};

struct RunningForm {
  anim::Bends bends;       // what his body shows now, degrees; a save changes the same ones (SaveRecoil)
  LimbLead stance;         // how much of the wide stance shows
  Vec3 hips;               // it lowers them by so much, metres of a normal body,
  float apart = 0;         // and sets each foot so far to its side
  int32_t of_save = false; // the hips are lowered by a save (SaveCrouch), not by the way he stands
  int32_t action = 2, style = 0;   // what he does (PlayerAction::kind) and how he is told to move (MoveOrder::style), said before his frame
};

struct FormView {
  int32_t clip = -1;
  int32_t clip_frames = 0;   // it has played
  float pace = -1.0f;        // of a run; below 0: none plays
  float turn = 0;            // degrees between his facing and his last step
  float kmh = 0;             // of that step
  bool arms_busy = false;    // a clip of their own plays over them
  RunningStyle own;
  float rate = 54.0f;
};

// The hips in a save, in the place of the wide stance. `height`: metres; none: no longer.
void crouch_in_save(RunningForm& form, std::optional<float> height, float rate);
// Once a frame, when the clip of the frame is known and before the body is moved.
void next_form(RunningForm& form, const FormView& view, const anim::MotionInfo& info);

}  // namespace pes::match
