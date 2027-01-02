// What the computer's goalkeeper does with the ball in his hands while it is in play: how long he keeps it, and to whom he then throws or punts it.
// Source: PES2021.exe 1.01.00, 0x142111DB0 (what a team has its men do; the part about its goalkeeper), 0x140509F60 (a throw far into space), 0x14050A210 (a low punt), 0x14050A4A0 (a throw).
// fidelity: compared with the original in recorded and made-up situations (hands_live.py).
// shortcut: what he does with it at a restart is not here; add it with the restarts (slice E).
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/keeper_sends.h"
#include "match/walk_sight.h"

namespace pes::match {

// A pass that a play of the team has for him (+1780).
struct PlannedPass {
  int32_t kind = 4;                          // 0 a throw into space, 1 a low punt when they counter-attack
  int32_t man = kNobodyInShape;
};

struct HandsSight {
  const WalkSight& around;
  const HandReach& reach;
  int32_t player = 0;                        // the goalkeeper; he has caught the ball himself
  int32_t held_frames = 0;                   // the one in which he caught it, and all since with this one (0x140A3E840)
  bool throws_far = false, low_punts = false;   // his skills
  std::array<int32_t, kShapeMen> heights{};  // centimetres
  // placeholder (PH-16): natively nobody asks, the team has no play, and it never counter-attacks at once; its own tasks and plays give these.
  std::array<bool, kShapeMen> asks{};        // who wants the ball from him
  std::span<const PlannedPass> plans;
  bool counters = false;                     // +46826: they want to be quick (meaning probable)
};

// What he is to do in this frame, the original's number of the work (KeeperTask): after_catch as long as he keeps it.
int32_t play_from_hands(const HandsSight& v, HandsPlan& plan);

}  // namespace pes::match
