// What the man with the ball does: which of the ways to decide it (HolderUnit) he tries in this frame, when the answer of one counts, which of the answers wins, and the order that follows from it.
// Source: PES2021.exe 1.01.00, 0x142110C90 and 0x142110D30 (the frame), 0x14210E200 (whether it is he), 0x1421111B0 with 0x1421112C0 (which units), 0x142111610 (whether one may), 0x142110370 and 0x14211EEC0
// (running them), 0x142110AC0 (for how long he thinks), 0x14210F110 (the choice), 0x14210E790 with its parts (the order), 0x14210DD60 with 0x142110840 (while he kicks). The original keeps a rhythm in which it
// could renew a part of this only (0x142117370), but sets it so that everything is renewed in every frame.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (holder_live.py, of=mind), but for these, which never answer here (PH-14): a mate who asks for the ball
// (pass_on_request), a pass at random, the feint, the goalkeeper who sends his men forward (keeper_directs), one_pattern and set_play. Play only: at a restart nobody decides anything here.
#pragma once

#include <array>
#include <cstdint>

#include "match/attack_image.h"
#include "match/holder_answer.h"
#include "match/holder_dribble.h"
#include "match/holder_passes.h"

namespace pes::match {

inline constexpr size_t kHolderUnits = static_cast<size_t>(HolderUnit::none);

// What he is sent to do.
struct HolderOrder {
  static constexpr int32_t kNoFeint = 151;
  int32_t valid = false;
  int32_t work = 0;                          // the kind of behaviour, in the original's numbers: 3 dribbles, 9 and 10 stop with the ball, 18 long pass, 19 cross, 21 clears, 22 short pass, 24 through ball, 25 shoots, 27 feint
  int32_t shot = 0;                          // ShotHow
  Vec3 at;                                   // where the shot is to go
  float clears = -1;                         // the way of a clearance, degrees
  int32_t whom = kNobodyInShape;             // gets the pass
  int32_t gives_and_goes = false, outjumps = false, ahead = false, over_them = false;   // HolderAnswer
  // Of a dribble or a feint.
  Vec3 to;
  int32_t pace = 2;                          // 0 to 4
  int32_t looks_up = false, turns = false;   // +56, +57; what these two and the next change is open
  int32_t flag_58 = false;
  int32_t goes_on = false;                   // HolderAnswer; only for a ball that he does not have yet
  int32_t feint = kNoFeint;
  float feint_way = 0;
  int32_t feint_side = 0, feint_goes_on = false;
  int32_t cancels = false;                   // he wants to break off his kick
};

// What one man keeps of it from frame to frame.
struct HolderMind {
  struct Unit {
    enum class Is : int32_t { off, ready, has_run };
    Is is = Is::ready;
    int32_t frame = -1;                      // in which it ran,
    HolderAnswer answer;                     // and what came of it; it counts only after some frames
  };
  HolderMemory moment;
  AttackStage stage = AttackStage::builds_up;
  std::array<std::array<int32_t, 4>, kShapeMen> room_frames{};   // Surroundings::frames
  // Of somebody who cannot get the ball now, what was true when he could last: some rules go by it.
  std::array<PlaceWorth, kShapeMen> worth{};
  Mates mates;
  AttackImage image;
  DribbleThoughts dribbling;
  PassMemory passing;
  std::array<Unit, kHolderUnits> units{};
  std::array<HolderAnswer, kHolderUnits> answers{};              // that counted in the last frame
  HolderAnswer dribble;                      // the one that he falls back on
  HolderUnit chosen = HolderUnit::none, decided = HolderUnit::none;   // in this frame, and the last one that led to an order
  HolderAnswer answer;                       // that of `chosen`
  Vec3 decided_at;                           // where he would have played the ball then
  int32_t may_cancel = true;                 // he has not broken off a kick yet
  int32_t last_kick = 0;                     // match frame
  HolderOrder order;
};

// He has the ball or goes for it, and nobody else of his team does. Not for somebody whom a user steers: that one always gets his orders from the pad.
bool is_ball_man(const HolderSight& sight);
// One frame. Whoever is not the ball man forgets everything and gets no order.
const HolderOrder& think_at_ball(HolderMind& mind, const HolderSight& sight, const DribbleTouches& touches);

}  // namespace pes::match
