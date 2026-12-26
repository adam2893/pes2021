// Which movement a player kicks with. choose_kick tries the types of movement that suit the kick one after the other, fit_kick finds for one type the
// clip, the frame of the touch and the place where he meets the ball in time.
// Source: PES2021.exe 1.01.00, the search 0x1408364D0 (kick_search.h lists its families); one type 0x140829E80 with what it calls: rows and clips 0x14071E6F0, 0x14071E570, 0x140838CA0; how late a movement may begin
// 0x1408336C0; what forbids one 0x140821E00, 0x140823AE0; how far he can change his step 0x1408325B0; the nearest miss 0x140830D50.
// fidelity: exact against the original run in the emulation oracle, except for directions out of a clip's own turn (last digits). Not included:
// opponents in the way (0x14082C5D0, taken as "nobody"), the second try for types 11 and 13 (0x14082D2D0), getting in the way of an opponent's kick
// (0x140824CE0). docs/me/slice-b.md, B6.
#pragma once

#include <cstdint>

#include "match/kick_situation.h"

namespace pes::match {

inline constexpr int32_t kNoKick = 151;  // the number after the last type

// What the search has found so far. It is handed from one type of kick to the next: later ones read why the earlier ones did not fit.
struct KickFit {
  int32_t type = kNoKick;
  int32_t height = 0, column = 0;  // of the clip: how high the ball is met (0 to 11), and the direction (18 columns)
  bool in_run = false, mirrored = false;
  int32_t frames = 0;              // of the match until the touch, without the way to the ball
  int32_t skipped = 0;             // of the clip's first frames
  int32_t reason = 7;              // why nothing fits: 0 found, 3 to 6 and 10 to 12 as in ReachResult, 7 no clip, 8 too high, 16 opponents; others not established
  bool second_touch = false;
  bool steady = false;             // he keeps his pace instead of taking the clip's
  float facing = 0;                // at the touch
  bool again = false;              // found, but another type may still be better
  bool keeps_up = false;           // with one of the movements tried he does not lose ground on the ball
  int32_t run_up_clip = 4389, run_up_frames = 0;  // the way to the ball before the kick; 4389: none
  float run_up_facing = 0;
  Vec3 place, aim;                 // where he stands at the touch; where the kick goes
  // The movement that misses the ball by the least, for a kick that has to come.
  int32_t nearly = kNoKick;
  bool nothing_nearly = false;
  float nearest_squared = 2500.0f;
  bool air_tried = false;          // the movements for a ball in the air have been tried
};

// The whole search. It may change what is asked for: a clearance can go into another direction. Without a movement `type` is kNoKick; `nearly` may still
// name one that comes close. Reads KickView::pitch.
KickFit choose_kick(KickSituation& situation, const PlayerMovement& motion, const KickView& view, MatchRandom& random);

// Tries one type of kick. `may_chase`: with a ball that runs away from him also movements that do not quite reach it. `other_pace`: also the movements of the
// other pace (standing for running) when his own speed allows them. True when a movement fits and no other type needs to be tried.
bool fit_kick(int32_t type, KickFoot feet, const KickSituation& situation, KickFit& found, bool may_chase, bool other_pace, const PlayerMovement& motion, const KickView& view, MatchRandom& random);

}  // namespace pes::match
