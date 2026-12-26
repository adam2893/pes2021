#include "match/skill_order.h"

#include <array>
#include <cmath>

#include "match/player_move_rules.h"

namespace pes::match {
namespace {
constexpr int32_t kTrap = 7;

// A direction within so many degrees of another one.
float within(float most, float of, float way) {
  const float off = turn_between(of, way);
  return std::fabs(off) <= most ? way : wrapped_sum(of, off < 0.0f ? -most : most);
}
}  // namespace

SkillOrder skill_order(const SkillCommand& command, const SkillAsker& who) {
  SkillOrder order{.command = command.number, .number = command.number, .other_side = command.other_side, .strength = command.strength};
  int32_t& number = order.number;
  bool& other = order.other_side;
  if (number == 28 && other) number = 29;
  if (number == 43) other = (who.frame & 1) == 0;
  if ((number == 41 || number == 42) && who.controls == 0) {
    number = 11;
  } else if (number == 11 || (number >= 41 && number <= 43)) {
    if (number == 42) other = !other;
    number = std::array{8, 9, 11}[static_cast<size_t>(who.frame % 3)];
  }

  const float facing = who.facing, way = math::wrapped_degrees(command.direction), aside = turn_between(facing, way) < 0.0f ? -45.0f : 45.0f;
  switch (number) {
    case 0: case 2: case 3: case 4: case 5: case 8: case 9: case 14: case 16: case 17: case 21: case 24: case 25: case 26: case 27: case 33: case 37: case 39: order.aim = way; break;
    case 6: case 7: order.aim = who.on_way_to ? direction(who.place, *who.on_way_to) : facing; break;
    case 11: order.aim = wrapped_sum(facing, other ? -90.0f : 90.0f); break;
    case 12:
      order.undirected = command.strength == 0.0f;
      order.aim = order.undirected ? direction(who.place, who.goal) : way;
      break;
    case 20: case 22: case 23: order.aim = within(135.0f, facing, way); break;
    case 28: order.aim = within(5.0f, wrapped_sum(facing, -45.0f), way); break;
    case 29: order.aim = within(5.0f, wrapped_sum(facing, 45.0f), way); break;
    case 30: order.aim = within(50.0f, wrapped_sum(facing, other ? -44.5f : 44.5f), way); break;
    case 31: order.aim = wrapped_sum(facing, aside); break;
    case 34: order.aim = within(10.0f, wrapped_sum(facing, aside), way); break;
    default: order.aim = math::wrapped_degrees(facing); break;
  }
  if (number == 25) number = 24;
  if (number == 23) number = 22;
  return order;
}

SkillAnswer answer_skill(const SkillOrder& order, const std::optional<SkillDecision>& decision, int32_t action, bool with_ball) {
  const int32_t number = order.number;
  if (number == 13 || (is_open_play_kick(action) && steps_on_ball(number))) return SkillAnswer::dropped;
  if (number == kStepOnBall) return with_ball || action == kTrap ? SkillAnswer::steps_on : SkillAnswer::dropped;
  if (decision && (decision->choice || decision->goes_on)) return SkillAnswer::begins;
  if (number == 35) return SkillAnswer::dropped;
  if (steps_on_ball(number)) return with_ball ? SkillAnswer::steps_on : SkillAnswer::dropped;
  const int32_t reason = decision ? decision->reason : kSkillTooLate;
  if (reason == 13 || (reason >= 15 && reason <= kSkillUntried)) return SkillAnswer::dropped;
  return (reason == 2 || reason == kSkillNoClip) && with_ball ? SkillAnswer::dropped : SkillAnswer::waits;
}

bool skill_order_ends(const SkillOrder& order, const WaitingSkill& now) {
  constexpr int32_t kStaggers = 15, kJostles = 72, kSkill = 18;
  if (now.own_trap || now.action == kStaggers || now.action == kJostles || (is_open_play_kick(now.action) && now.own_touch)) return true;
  if (order.number == 14 || order.number == 16) return now.own_touch || !now.walks_on || now.steadily;
  return order.number == 17 && now.action == kSkill && (now.trick == 63 || now.trick == 64 || now.trick == 137 || now.trick == 138);
}

}  // namespace pes::match
