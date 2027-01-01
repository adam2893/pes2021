#include "match/holder_kick.h"

#include <algorithm>
#include <cmath>

#include "match/holder_eyes.h"
#include "match/holder_mind.h"
#include "match/kick_motion.h"
#include "match/kick_order.h"
#include "match/match_board.h"
#include "match/match_state.h"
#include "match/pitch_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr uint8_t kUsualLoft = 2, kHighLoft = 3;
constexpr int32_t kAlwaysLong = 13;                       // WalkSight::idea
constexpr int32_t kBasePosition = 1, kLastRun = 31, kBehindRun = 30, kSentLong = 7;   // kinds of work, and HolderSight::sent

struct KickMaker : SightEyes {
  const HolderOrder& o;

  // To where he runs on his own, and a third of a second further the way he goes. 0x1405C6760
  Vec3 to_his_feet(int32_t whom) const {
    const PitchPlayer& him = body(whom);
    Vec3 at = him.position + him.wants_to_go;
    if (!gait_stands(him.gait)) go(at, math::wrapped_degrees(around.moves_to(whom)), level(around.expected(whom), {}) * 20.0f);
    return at;
  }

  // 0x140976C10
  Vec3 into_his_way(int32_t whom) const {
    const Vec3 there = soon(whom, whole_rate / 5);
    const float x = pitch.goal.line - 2.0f, z = pitch.half_width - 2.0f;
    return {there.x <= x ? std::fmax(-x, there.x) : x, 1.0f, there.z <= z ? std::fmax(-z, there.z) : z};
  }

  // The way to him is closed: over the others, to where he has the most room before them. 0x1409778B0
  Vec3 over_them(int32_t whom, float high) const {
    const size_t man = static_cast<size_t>(whom % kShapeMen);
    const PitchPlayer& him = body(whom);
    const int32_t work = around.walker(whom).work;
    const float attack = he.attack;
    if (around.idea == kAlwaysLong && work == kBasePosition && around.men[man].at_once) {
      const float runs = direction(him.position, around.walker(whom).way_end), turn = math::turn(attack, runs);
      Vec3 at = him.position;
      go(at, math::wrapped_degrees(std::fabs(turn) > 80.0f ? attack + (turn < 0.0f ? -80.0f : 80.0f) : runs), 15.0f);
      const float z = pitch.half_width - 3.0f;
      at.z = at.z <= z ? std::fmax(-z, at.z) : z;
      return at;
    }
    if ((work == kBehindRun || work == kLastRun) && s.sent[static_cast<size_t>(he.man)] == kSentLong) return around.walker(whom).way_end;
    const Vec3 from = soon(whom, static_cast<int32_t>(rate * 0.5f + 0.5f));
    Vec3 best{from.x, high, from.z};
    go(best, math::wrapped_degrees(attack), 15.0f);
    const float widest = off(attack, bearing(he.player, whom));
    const float aside = math::turn(direction(he.place, from), direction(he.place, {he.up * pitch.goal.line, 0.0f, 0.0f})) >= 0.0f ? 1.0f : -1.0f;
    float least = 100000.0f;
    for (int32_t n = 0; n < 4; ++n) {
      Vec3 at = from;
      go(at, math::wrapped_degrees(aside * static_cast<float>(n * 5) + attack), 10.0f);
      if (along(at) > pitch.penalty_mark_x) at.x = pitch.penalty_mark_x * he.up;
      if (off(attack, direction(he.place, at)) > widest) continue;
      if (n != 0 && metres_to_edge(pitch, at, direction(team.ball, at)) < 10.0f) continue;
      if (std::fabs(at.z) + 5.0f > pitch.half_width) continue;
      const float clear = level(body(nearest_to(at, others)).position, at);
      if (clear < 5.0f) continue;
      if (const float away = level(him.position, at) - clear; least > away) best = at, least = away;
    }
    return best;
  }

  void shoot(KickCommand& c, bool& missing) const {
    const Vec3& ball = s.ball->point(0).position;
    c.wish.note.aim = o.at, c.direction = direction(ball, o.at);
    const float metres = std::sqrt(around.kept->goal(he.up).ball_squared);
    switch (static_cast<ShotHow>(o.shot)) {
      case ShotHow::over_keeper: c.through = 2, c.power = math::ramp_up(metres, 10.0f, 35.0f) * 0.2f + 0.55f; return;
      case ShotHow::curled: c.through = 1, c.power = math::ramp_up(metres, 10.0f, 35.0f) * 0.3f + 0.6f; return;
      case ShotHow::none: return;
      case ShotHow::knuckled: c.no_spin = true; break;
      case ShotHow::from_air: missing = true; break;      // a flag of the request (8) whose readers are not known yet
      case ShotHow::straight: break;
    }
    c.power = math::ramp_up(metres, 3.0f, 25.0f) * 0.3f + 0.4f;
    if (team.holder != he.player) return;
    if (metres < 6.0f) c.power = 0.7f;
    else if (metres > 30.0f) c.power += 0.1f;
  }
};

}  // namespace

std::optional<HolderKick> kick_of(const HolderOrder& o, const HolderSight& sight) {
  HolderKick out;
  KickOrder& order = out.order;
  KickCommand& c = order.command;
  const bool passes = o.work == kTaskShortPass || o.work == kTaskLongPass || o.work == kTaskCross || o.work == kTaskThroughPass;
  if (o.valid == 0 || !(passes || o.work == kTaskClearance || o.work == kTaskShot)) return {};
  if (passes && !is_player(o.whom)) return {};
  const Holder he = holder_of(sight);
  const KickMaker make{{sight, he}, o};
  order.aim_kind = o.work, c.loft = kUsualLoft;
  Vec3& aim = c.wish.note.aim;
  if (passes) c.wish.receiver = o.whom;
  switch (o.work) {
    case kTaskShortPass:
      order.action = kGroundPass, c.turned = o.gives_and_goes != 0, aim = make.to_his_feet(o.whom);
      if (sight.touch.kind == BallControl::kHeld && sight.touch.by == he.player && make.around.walker(he.player).action != kDropsBall) order.action = kKeeperThrow;   // 0x140A6D420
      break;
    case kTaskThroughPass:
      order.action = kGroundPass, out.missing = true;
      c.power = 1.0f, c.direction = math::wrapped_degrees(make.to_goal(he.player)), c.through = o.outjumps != 0 ? 2 : 0;
      aim = make.to_his_feet(o.whom), c.wish.asked_speed = 10.0f;
      break;
    case kTaskLongPass:
      order.action = kAirPass, aim = make.into_his_way(o.whom);
      if (o.outjumps != 0) c.loft = kHighLoft, aim.y = static_cast<float>(make.body(o.whom).height) / 100.0f + 0.3f;
      if (o.over_them != 0) aim = make.over_them(o.whom, aim.y);
      break;
    case kTaskCross:
      order.action = kAirPass, out.missing = true;
      c.loft = o.outjumps != 0 ? kHighLoft : o.ahead != 0 ? 0 : kUsualLoft, aim = make.into_his_way(o.whom);
      break;
    case kTaskClearance: {
      order.action = kAirPass, c.power = 1.0f, c.direction = o.clears >= 0.0f ? o.clears : sight.clears_anyway;
      const KickSide from{.place = he.place, .ball = sight.ball->point(0).position, .facing = he.facing, .side = he.up, .pitch = make.pitch, .next = make.team.ball};
      aim = aim_of_clearance({.task = kTaskClearance, .direction = c.direction, .stick = 1.0f, .power = c.power}, from, false);
      break;
    }
    default:
      order.action = kShot, make.shoot(c, out.missing);
  }
  order.look_at = aim;
  if (c.turned) order.look_at = he.place + Vec3{he.up * 10.0f, 0.0f, 0.0f};   // where he runs on to
  if (passes) c.wish.note.second = aim;
  return out;
}

}  // namespace pes::match
