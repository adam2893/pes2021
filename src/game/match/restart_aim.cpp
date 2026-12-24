#include "match/restart_aim.h"

#include <cmath>

#include "math/angle.h"
#include "math/ramp.h"

namespace pes::match {

namespace {
using math::ramp_up;
using math::Vec3;

float share_of_ability(float ability) { return ramp_up(ability, 40.0f, 99.0f); }
float shift(int32_t millimetres) { return static_cast<float>(millimetres) / 1000.0f; }

// Up to where the target of a penalty can move, in metres (0x1406B4000).
float penalty_error(const KickCommand& c, const RestartAim& a) {
  const KickAbilities& ability = a.kicker.abilities;
  const float skill = share_of_ability(
      static_cast<float>(static_cast<int32_t>(static_cast<float>(a.place_kicking) * 0.6f + static_cast<float>(ability.finishing) * 0.4f)));
  const Vec3& aim = c.wish.note.aim;
  float size = ability.has(Skill::PenaltySpecialist) ? 0.4f : 0.5f;
  if (c.through_air()) size = size + (ability.has(Skill::ChipShotControl) ? 0.2f : 0.4f);
  const float steady = skill * 0.2f;
  size = (size - steady) + ramp_up(c.power, 0.2f, 1.0f) * (0.8f - skill * 0.3f);
  size = size + ramp_up(std::fabs(aim.z), a.goal.half_width / 3.0f, a.goal.half_width * 0.9f) * (0.15f - skill * 0.1f);
  return size + ramp_up(aim.y, a.goal.height * 0.25f, a.goal.height * 0.9f) * (0.3f - steady);
}

// The error is even on both sides, except for the height of a shot: it goes up three times in four.
void scatter(Vec3& aim, const RestartAim& a, bool at_goal, MatchRandom& random) {
  const float distance = math::length(a.ball - aim);
  float skill = share_of_ability(static_cast<float>(a.place_kicking));
  skill = skill * skill;
  if (!at_goal) {
    const float far = ramp_up(distance, 18.0f, 38.0f) * 0.5f + 0.45f;
    const auto size = static_cast<int32_t>(((3.0f - skill * 1.5f) * far + (1.5f - skill * 0.75f)) * 1000.0f);
    aim.z = aim.z + shift(random.either_way(size));
    aim.x = aim.x + shift(random.either_way(size));
    return;
  }
  const float far = ramp_up(distance, 15.0f, 30.0f) * 0.3f + 0.45f, level = math::ramp_down(static_cast<float>(a.team_level), 0.0f, 6.0f);
  const float high = ramp_up(aim.y, 0.0f, a.goal.height);
  const auto size = static_cast<int32_t>(((((2.5f - skill * 1.5f) * far + (1.5f - skill)) + (1.0f - skill * 0.5f) * high) + level * 0.5f) * 1000.0f);
  aim.z = aim.z + shift(random.either_way(size));
  const bool up = random.chance(75);
  const int32_t change = random.below(size);
  aim.y = aim.y + shift(up ? change : -change);
  if (aim.y < 0.0f) aim.y = 0.0f;
}

// The stick back towards the player lifts the ball, forward keeps it low; to the side it curls.
void read_stick(KickCommand& c, bool at_goal, bool left_footed) {
  const Vec3 stick{c.curl, 0.0f, c.forward};
  const float out = math::length(stick), from_back = std::fabs(math::turn(180.0f, math::direction_degrees(stick)));
  if (out > 0.5f) c.lift = from_back < 22.5f ? 1.0f : from_back < 66.5f ? 0.5f : from_back < 112.5f ? 0.0f : from_back < 157.5f ? -0.5f : -1.0f;
  float curl = 0.1f;
  if (out > 0.0f && from_back >= 22.5f) curl = from_back < 66.5f ? 0.5f : from_back < 112.5f ? 0.75f : from_back < 157.5f ? 1.0f : 0.1f;
  const bool curls = curl > 0.3f;
  c.curl = curl * (curls ? (stick.x >= 0.0f ? -1.0f : 1.0f) : left_footed ? -1.0f : 1.0f);
  if (!at_goal) c.forward = -0.45f;
  else c.forward = curls ? (curl - 0.5f) * 1.6f + 0.2f : -0.3f;
}
}  // namespace

void set_up_restart(KickCommand& c, const RestartAim& a, MatchRandom& random) {
  Vec3& aim = c.wish.note.aim;
  bool at_goal = false;
  switch (a.kicker.action) {
    case kPenalty: {
      if (a.keeps_target) return;
      const auto size = static_cast<int32_t>(penalty_error(c, a) * 1000.0f);
      aim.z = aim.z + shift(random.either_way(size));
      aim.y = aim.y + shift(random.either_way(size));
      if (aim.y < 0.0f) aim.y = 0.0f;
      return;
    }
    case kFreeKickShot:
    case kSecondFreeKickShot:
    case kQuickShot: at_goal = true; break;
    case kFreeKickCross:
    case kSecondFreeKickCross:
    case kQuickAirPass:
    case kCorner: break;
    case kGoalKick: return read_stick(c, false, a.kicker.abilities.left_footed);
    default: return;
  }
  if (c.power <= 0.0f && aim.y >= 0.0f) scatter(aim, a, at_goal, random);
  else read_stick(c, at_goal, a.kicker.abilities.left_footed);
}

}  // namespace pes::match
