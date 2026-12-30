// How long a goalkeeper needs before he can answer to what has happened to the ball: a time that every touch sets anew and that then runs down.
// Source: PES2021.exe 1.01.00, 0x140502190 (once a frame), 0x1404FDD20 (a kick, a deflection) and 0x140502A3D with 0x140503430 (a touch of somebody who dribbles or does a skill move).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (keeper_reaction_check.py), but for what the comments name as left out.
#pragma once

#include "match/keeper_mind.h"
#include "match/match_state.h"
#include "match/save_choice.h"

namespace pes::match {

struct ReactionView {
  const KeeperMindView& mind;
  const SaveConstants& constants;
  const BallHistory& history;
  int32_t ability_21 = 40;                   // 40 to 99; which it is is not established
  int32_t level = 0;                         // of the computer that plays his side, a hundred for each of the seven
  int32_t gait = 0;                          // published gait of his action; 1: he had stopped the ball (probable)
  int32_t waited = 0;                        // match frames that he has waited already (probable)
  bool pass_flies = false;                   // the last touch is a pass through the air and no low cross,
  bool low_cross = false;                    // or it is a low cross (kinds 3 and 4 of lofted passes; meaning probable)
  bool expects_low_cross = false, expects_through_pass = false;   // his side has the marks 11 and 12 on the common board (meanings probable, by what they speed up)
  bool ball_placed = false;                  // FlightCause::Placed
  bool helped = false;                       // a user who lets the game help him plays his side; meaning not established
  Vec3 ball_before;                          // Ball::last_velocity
  Vec3 comes_out_to;                         // KeeperMemory's
  struct {
    int32_t player = kNoPlayer;              // who has the ball, or else plays it next (NextPlay::player; the original partly takes the first of the other side)
    int32_t gait = 0;                        // as `gait`; 5: he stops it dead (probable)
    int32_t trap = 0;                        // kind of his trap
    bool touches_now = false;                // his movement comes to its next touch in this frame: mark 19 of his action
    bool turned = false;                     // the skill move has turned the ball: mark 11 of his action
    float turns_to = 0, leaves_to = 0;       // where the skill move takes the ball, above 180: not known; where he then goes
  } dribbler;
};

// The time that is left after this frame, match frames. The time before is `mind.asks.reaction`.
// shortcut: his side has one goalkeeper and all eleven on the pitch; the works 51 and 54, which only the others get, have rules of their own; add them with the others' decisions (slice D).
// shortcut: a direct free kick has a rule of its own in the frame after it (0x1404FC0D0); add it with the restarts (slice E).
// Left out: a time for somebody who had stopped the ball and loses it, which a switch in the game's own data turns off (pes15Test.o, number 9).
int32_t next_reaction(const ReactionView& v);

}  // namespace pes::match
