// The taker of a penalty: how a user aims it, where the taker stands before it, and with which movements he waits, runs up and strikes.
// Source: PES2021.exe 1.01.00, the user's aim 0x1408ABC30 and his button 0x1408B74C0 with 0x1408B7510, what of both reaches the player 0x140A66580; the taker's place 0x140782930; his actions 53 (0x140782770) and
// 54 (0x140783700, 0x140782E00); the computer's aim 0x1409BD730.
// fidelity: exact as far as penalty_kick_check.py compares it (docs/me/slice-c.md). Not here: the aim in steps that a setting of the user turns on (0x1408ABF50).
#pragma once

#include <cstdint>
#include <optional>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/kick_command.h"
#include "match/player_command.h"
#include "match/restart_kicks.h"

namespace pes::match {

inline constexpr int32_t kWaitsAtPenalty = 53;   // PlayerAction::kind; the next one is the kick, kPenalty

struct PenaltyTaker {
  uint32_t number = 0;
  int32_t style = 0;          // of the run-up, ability 15
  bool left_footed = false;
};

// Where the ball is to cross the goal line: a stick at rest means the middle of the goal, towards the goal means high, back low. `side`: 1 or -1, the end he shoots at.
Vec3 penalty_aim(const Stick& stick, float side, const GoalFrame& goal, const PenaltyConstants& constants);
// The computer's: the middle, low, and a power that the frame of the match gives.
KickCommand penalty_of_computer(const Vec3& ball, int32_t match_frame, const GoalFrame& goal);

// The movements before the strike. `runs_up`: the one that takes him to the ball, else the one in which he waits.
int32_t penalty_clip(const anim::AnimationData& animation, const PenaltyTaker& taker, bool runs_up);
struct PenaltyStand { Vec3 place; float facing = 0; };
PenaltyStand penalty_stand(const anim::AnimationData& animation, const PenaltyTaker& taker, float body, const Vec3& ball, float way);

// The strike: he meets the ball where it lies.
struct PenaltyStrike {
  int32_t clip = -1;
  float way = 0;              // of the kick
  bool reaches = false;       // without it he goes on with his run-up, and nothing below counts
  int32_t touch = 0;          // frames of the match until the touch
  Vec3 place, last_step;      // at the touch; the step in metres per frame
  float facing = 0;           // at the touch
};
PenaltyStrike penalty_strike(const anim::AnimationData& animation, const KickCommand& command, int32_t style, const Vec3& ball, const ReachStart& from, bool mirrored);

// The button of a user whose player waits: power as long as it is held, and the kick when it is let go or the power is full. `aim`: penalty_aim() of this frame.
std::optional<KickCommand> penalty_of_user(const Pad& pad, bool waits, const Vec3& aim, float rate, KickPress& press, uint32_t buttons_before);

}  // namespace pes::match
