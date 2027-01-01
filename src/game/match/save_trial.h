// Could the goalkeeper make this save? The search for a movement (save_choice.h) as a question, before he decides: what it finds, whether that movement suits the ball,
// and how many frames he could still wait. His decision asks it for one point of the ball's path after the other.
// Source: PES2021.exe 1.01.00, 0x140753FC0 with 0x14075CF50 and 0x14075CDB0 (what does not suit), 0x14074BF50 (whether he may leave his present movement), 0x14074CA30 (a catch
// that ends outside his area).
// fidelity: exact against the original function run in the emulation oracle, with made-up situations. Two of its rules can never hold and are left out (docs/me/slice-c.md).
#pragma once

#include <optional>

#include "match/pitch_measures.h"
#include "match/save_choice.h"

namespace pes::match {

// Reasons of SaveTrial::why_not, beside those of SeenBall and ReachResult.
inline constexpr int32_t kNoSuchSave = 9, kLeavesArea = 15;

struct SaveTrialView {
  const PitchMeasures& pitch;
  float pelvis = 0;                // how high it is now, metres
  int32_t touch = 0;               // the number of the touch that his present movement comes to
  bool holds_ball = false;         // in his hands (bits 0x20 and 0x40 of the player's flags)
  bool ball_dead = false;
};

struct SaveTrial {
  bool can = false;                // if he begins in this frame, or a little later than he should
  int32_t why_not = 0;             // 0: he could, but not now
  int32_t spare = 0;               // match frames that he can still wait; below 0 he is too late
  int32_t frames = 0;              // until his hands are at the ball
  SaveClass wanted;
  int32_t clip = anim::kNoClip, step_clip = anim::kNoClip;   // without a movement that suits: the nearest one
  Vec3 hands;                      // on the pitch, at the touch
  Vec3 ball;                       // in the axes he has after the step
  float parried_to = 0;            // direction on the pitch
  float speed = 0;                 // of the movement: at which it would meet the ball in time, 1 as recorded
  std::optional<bool> steps_first; // whether a step comes before it; the original tells it only of a dive as far as he can
  bool out_of_run = false;         // he breaks off a run for it
  bool meets_elsewhere = false;    // SaveChoice::manner 8
  bool awkward = false;            // after a turn that takes all he has, from the ground, or with a movement of group 34
};
// `s`: SaveSituation::until is one frame less than the frame he is asked about, and SaveSituation::seen the ball in that frame.
SaveTrial try_save(const SaveSituation& s, const SaveTrialView& view);

// He moves away from where he has to be, too fast to do it out of his stride. 0x1407550E0
bool breaks_off_run(const SaveSituation& s);

}  // namespace pes::match
