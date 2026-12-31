// Which parts of a player the ball flies through while he does something, and with which he plays it.
// Source: PES2021.exe 1.01.00: 0x1406EBC10 (legs), 0x1406EBD00 (arms), 0x1406EBDF0 (trunk), 0x1406F02F0 (one part), 0x1406EE3D0 (after his own touch), 0x1406F8060 (a touch of somebody else); at the
// touches of a clip 0x1407A6F30 and 0x1407D0390 (dribble), 0x14071B350 (kick), 0x14079DD40 and 0x14079E990 (trap), 0x1407D29A0 and 0x1407D3E30 (skill move),
// 0x140786C60 and 0x140786850 (slide), 0x14078CE90 and 0x14078C820 (tackle).
// fidelity: behavioural; compared with the original's own switches in the recorded scenes (docs/me/slice-c.md). Not included: headers and volleys that wait for
// the ball, the exceptions of three clips of kicks.
#pragma once

#include <cstdint>

#include "anim/animation_data.h"

namespace pes::match {

struct MoveMatch;

// How the parts of a player stand to the ball, a bit for each number (Contact::part).
struct BallParts {
  static constexpr uint32_t kLegs = 0x7E, kArms = 0x77000, kTrunk = 0x8F80;
  uint32_t through = 0;  // the ball flies through them
  uint32_t takes = 0;    // with these he plays it

  void let_through(uint32_t which) { through |= which, takes &= ~which; }
  void take_with(uint32_t which) { takes |= which, through &= ~which; }
  bool takes_with(int32_t part) const { return (takes >> part & 1) != 0; }
};

constexpr uint32_t part_bit(int32_t part) { return 1u << part; }
constexpr uint32_t whole_leg(int32_t part) { return part > 3 ? 0x70 : 0x0E; }   // thigh, shin and foot on the side of this one

// When a trap is over and with which parts of the legs the player then lets the ball pass (trap.o).
struct TrapRelease {
  int32_t after_touch = 0;   // 60ths of a second
  bool feet = false, shins = false, thighs = false;
};

// His clip in this frame, before it moves on.
struct PlayedClip {
  int32_t clip = -1;
  bool mirrored = false;
  int32_t touch = 0;         // of the clip, the next one
  float seconds = 0, speed = 1.0f, rate = 60.0f;
};

// The part that meets the ball at a touch of a clip.
int32_t touching_part(const anim::MotionInfo& info, const PlayedClip& now);

// At the beginning of the frame after he has played the ball: it does not meet him again. `technique`: of a kick (KickType).
void let_go_after_touch(BallParts& parts, int32_t action, int32_t duel_step, int32_t technique);

// After his action. Once the ball has touched somebody else he no longer plays it, and in the first frames it does not fly through him either.
void forget_after_touch(BallParts& parts, int32_t player, int32_t action, const MoveMatch& match);

// What the clip's touches switch while the action goes on.
struct PartsOfAction {
  int32_t action = 0;
  bool on_the_way = false;   // a tackle or a slide that has not had its touch
  int32_t technique = 0;     // of a kick (KickType)
  bool too_late = false;     // somebody else has touched the ball since the kick's clip began
  bool misses = false;       // a kick that does not quite reach the ball (KickPlan::nearly)
  bool pushed_off = false;   // the pushes of the last frames have carried him away: the ball meets one who heads it as it would anybody
};
void switch_at_touches(BallParts& parts, const PartsOfAction& doing, const PlayedClip& now, const TrapRelease& release, const anim::MotionInfo& info);

// The touch of a trap: from now on this part plays the ball, and those around it. `height`: TrapMemory::height.
void take_at_trap(BallParts& parts, int32_t part, int32_t height);

// A clip of a kick, a trap or a skill move starts.
struct PartsAtStart {
  int32_t action = 0;
  int32_t type = -1, technique = 0;  // of a kick
  bool runs_up = false;              // it only leads to the kick
  bool has_ball = false;
};
void switch_at_start(BallParts& parts, const PartsAtStart& starts);

}  // namespace pes::match
