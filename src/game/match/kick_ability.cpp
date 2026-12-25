#include "match/kick_ability.h"

#include <cmath>

#include "math/angle.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

using math::ramp_down;
using math::ramp_up;

float kick_ability(const Kicker& k, const KickSpinSetting& s, bool stance_counts) {
  const KickAbilities& a = k.abilities;
  const int type = or_default(k.motion, k.action).type, technique = kick_type(type).technique;
  const bool shot = k.action == kShot;
  float ability = 0;
  if (technique <= 1) {
    ability = a.heading;
    if (shot && a.has(Skill::Heading)) ability = ability + 5.0f;
  } else {
    const bool low = (k.action == kGroundPass || k.action == kAirPass) && (in(k.clip_request, 1, 3) || k.clip_request == 7);
    ability = shot ? a.finishing : low ? a.low_pass : a.lofted_pass;
    const auto add = [&](Skill skill, bool fits) {
      if (fits && a.has(skill)) ability = ability + 5.0f;
    };
    add(Skill::PinpointCrossing, s.cross);
    add(Skill::KnuckleShot, k.clip_request == 12);
    add(Skill::LongRangeDrive, shot && in(type, 100, 104));
    add(Skill::ChipShotControl, k.clip_request == 11);
    add(Skill::LongRangeShooting, shot && technique == 4 && s.pitch.area_line > std::fabs(k.position.x));
    add(Skill::ThroughPassing, in(k.clip_request, 3, 4));
    add(Skill::HeelTrick, technique == 8);
    if (stance_counts && k.stance < 360.0f) {
      const float aside = std::fabs(math::turn(math::wrapped_degrees(k.stance), math::direction_degrees(s.speed.aim - k.position)));
      ability = ability + ramp_up(k.approach, 0.15f, 0.3f) * (ramp_down(aside, 60.0f, 120.0f) * 8.0f + 2.0f);
    }
    if (a.left_footed != k.with_left) {
      const float weak = ramp_down(static_cast<float>(a.weak_foot), 0.0f, 3.0f);
      ability = ability - static_cast<float>(static_cast<int32_t>(weak * (technique == 4 ? 22.0f : 12.0f) + 3.0f));
    }
  }
  if (ability < 60.0f) ability = (ability - 40.0f) * 0.1f / 20.0f + 0.0f;
  else if (ability < 95.0f) ability = (ability - 60.0f) * 0.85f / 35.0f + 0.1f;
  else ability = (ability - 95.0f) * 0.05f * 0.25f + 0.95f;
  return std::fmax(0.0f, ability);
}

float kick_pressure(const Kicker& k, const KickSpinSetting& s, const NearestOpponents& opponents) {
  const float ability = kick_ability(k, s), skill = ability * ability;
  const float way = math::direction_degrees(s.speed.aim - s.speed.path.point(1).position);
  float most = 0;
  for (const auto& o : opponents) {
    if (!o) continue;
    const float distance = std::sqrt(o->distance_squared);
    const float off_line = std::fabs(math::turn(way, math::wrapped_degrees(o->direction)));
    const float facing = std::fabs(math::turn(k.facing, o->facing));
    float threat = 0;
    if (o->goalkeeper) {
      threat = k.clip_request == 11 ? 1.0f - skill * 0.7f : 2.0f - skill * 1.5f;
    } else if (in(o->doing, 8, 10)) {
      threat = k.state <= 1 && o->state <= 1 ? 1.3f - skill * 0.4f : 0.8f - skill * 0.6f;
    } else if (o->doing == 11) {
      threat = 1.3f - skill * 0.8f;
    } else if (o->doing == 13 || o->doing == 14) {
      threat = 1.0f - skill * 0.7f;
    } else if (o->doing == 21) {
      threat = -1.0f;
    }
    // A fitted sum of products: the game's own numbers (0x14344EF78).
    float sum = 0.012021291f * (off_line * distance) + 0.0f;
    sum = sum + 0.000172397005f * (facing * distance);
    sum = sum + 0.0983472764f * (threat * distance);
    sum = sum + (facing * off_line) * 0.000197643007f;
    sum = sum + (threat * off_line) * 0.00139954197f;
    sum = sum + (threat * facing) * 0.00247611199f;
    sum = sum + -2.25033712f * distance;
    sum = sum + -0.0486607775f * off_line;
    sum = sum + facing * -0.00298282108f;
    sum = sum + threat * 2.75729251f;
    sum = sum + 8.71845913f;
    most = std::fmax(sum * 0.1f, most);
  }
  return most <= 1.0f ? std::fmax(0.0f, most) : 1.0f;
}

}  // namespace pes::match
