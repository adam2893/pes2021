// From the command for a skill move, as the second stick gives it, to what the player is asked to do; and what becomes of it while he cannot do it yet.
// Source: PES2021.exe 1.01.00, 0x14094EAE0 (number, side and aim), 0x14094F1A0 and 0x14094EA20 (the order), 0x140931360 and 0x140930FA0 (how it waits).
// fidelity: the rules one by one. Not included: what the original looks at when he does not have the ball yet (whether somebody else reaches it within
// 0.3 s, 0x140A53690), duels, during which it drops the order, and one case in which it keeps an order without a movement (number 22, just trapped).
#pragma once

#include "match/player_move.h"
#include "match/skill_choice.h"

namespace pes::match {

// The command that a gesture stands for.
struct SkillCommand {
  int32_t number = kNoTrick;     // 0 to 43
  bool other_side = false;
  float direction = 0;
  float strength = 0;            // 0 to 1
};
struct SkillAsker {
  Vec3 place;
  float facing = 0;
  Vec3 goal;                     // that he attacks
  std::optional<Vec3> on_way_to; // where his commands so far lead him
  int32_t controls = -1;         // SkillView::controls
  int32_t frame = 0;             // of the match
};
SkillOrder skill_order(const SkillCommand& command, const SkillAsker& who);

inline constexpr int32_t kStepOnBall = 14;  // no skill move of its own: he dribbles with short steps (DribbleOrder::manner 1; the name is a guess)
inline bool steps_on_ball(int32_t number) { return number >= kStepOnBall && number <= 16; }

enum class SkillAnswer {
  begins,       // he can do it now
  waits,        // not yet
  steps_on,     // kStepOnBall instead
  dropped
};
// `decision`: what choose_skill says to the order in this frame; nothing if his present action, `action`, does not let him begin one.
SkillAnswer answer_skill(const SkillOrder& order, const std::optional<SkillDecision>& decision, int32_t action, bool with_ball);

// How many frames an order waits at most: longer while he takes the ball.
int32_t skill_waits(int32_t action, float rate);

}  // namespace pes::match
