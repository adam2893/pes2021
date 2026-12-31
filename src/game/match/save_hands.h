// How a goalkeeper's hands are drawn to the ball in the last tenth of a second before they meet it, and let go of it.
// Source: PES2021.exe 1.01.00, 0x140763D40 (begins), 0x14074E290 (from frame to frame), 0x14076ECB0 (by how much he misjudges the height).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (distances to 0.02 mm); misjudged_height is read only.
#pragma once

#include <array>
#include <cstdint>

#include "match/ball_path.h"
#include "match/limb_lead.h"
#include "match/match_random.h"
#include "match/pitch_math.h"
#include "match/save_recoil.h"

namespace pes::match {

// Part of SaveMemory.
struct SaveHands {
  int32_t begun = false;       // at most once in a save
  int32_t as_in_clip = false;  // his other hand goes where the movement has it beside the one at the ball (SaveClip::hands_apart)
  int32_t at_chest = false;    // it would come too far from his chest and is held back
  float share = 0, change = 0, most = 0;  // how much of it shows, 0 to 1; by how much more in a frame; how far it goes
  float misjudged = 0;         // metres by which he takes the ball to be higher than it is
};

// What the rules read of a frame, beside the RecoilSituation.
struct HandsSituation {
  const RecoilSituation& save;
  const BallPath& ball;
  int32_t step = 0;              // SaveMemory::step
  int32_t since = 0;             // frames since the save began
  int32_t until = 0;             // frames from there until he meets the ball, as the order had it,
  int32_t planned = 0;           // and as the movement has it
  bool touched = false;          // he has played the ball in this frame
  bool aimed_anew = false;       // SaveMemory::aimed_anew
  bool mirrored = false;
  float touch = 0;               // of the movement, seconds from its beginning
  SaveRecoil::Arms arms_way = SaveRecoil::Arms::nothing;
  // On the pitch, after the last frame.
  Vec3 place;
  float facing = 0;
  Vec3 meets;                    // where he means to have the ball
  Vec3 hands_then;               // SaveStart::hands
  std::array<Vec3, 2> hands;     // his wrists, left and right
  Vec3 chest;
  Vec3 holds;                    // from the wrist of the hand at the ball to the ball, as the movement holds it (anim::Hold); zero without one
  float palm_above = 0;          // metres from that wrist up to the palm
};

// The misjudged height. `over`: frames that the save takes longer than the ball. Draws once for a late block, and in a dive at a ball without spin.
float misjudged_height(SaveKind kind, bool late_block, int32_t no_spin_kind, int32_t reach, int32_t over, bool found, float rate, MatchRandom& random);
void begin_hands(SaveHands& hands, const HandsSituation& s);
// Once at the end of every frame of a save.
HandsOrder lead_hands(SaveHands& hands, const HandsSituation& s);

}  // namespace pes::match
