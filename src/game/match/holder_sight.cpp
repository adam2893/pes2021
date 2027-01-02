#include "match/holder_sight.h"

#include <cmath>

#include "match/action_groups.h"

namespace pes::match {
namespace {
constexpr int32_t kLooksForPass = 72;        // a kind of action; the name is a guess
constexpr int32_t kTraps = 7;
constexpr int32_t kGetsPass = 5;             // a kind of work
constexpr int32_t kHeldCause = 4;            // FlightCause
}  // namespace

float HolderSight::ball_kmh() const {
  const float rate = team().rate;
  return ((rate * 60.0f) * 60.0f) / 1000.0f * (std::sqrt((ball->velocity.y * ball->velocity.y + ball->velocity.x * ball->velocity.x) + ball->velocity.z * ball->velocity.z) / rate);
}

float HolderSight::kmh(int32_t who) const {
  const Vec3 step = around->expected(who);
  return kmh_from(std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z), team().rate);
}

Holder holder_of(const HolderSight& sight) {
  const ShapeSight& team = sight.team();
  const PitchPlayer& body = sight.body();
  Holder he{.player = sight.player, .man = sight.player % kShapeMen, .side = team.side, .attack = sight.around->up_way(), .up = team.up, .place = body.position, .facing = body.facing};
  he.along = {he.up * he.place.x, 0.0f, he.up * he.place.z};
  if (runs_with_ball(sight.me().action)) he.facing = math::wrapped_degrees(he.facing + math::turn(he.facing, sight.asked) * 0.5f);
  he.role = sight.around->shape().plan_roles[static_cast<size_t>(he.man)];
  return he;
}

bool in_fan(const Vec3& place, const Vec3& from, float way, float width, float far, float near) {
  const float squared = level_squared(place, from);
  return far * far > squared && squared > near * near && width * 0.5f > std::fabs(math::turn(way, direction(from, place)));
}

MenInFan men_in_fan(const HolderSight& sight, int32_t side, const Fan& fan, bool keeper, float frames) {
  const WalkSight& around = *sight.around;
  const ShapeSight& team = *around.team;
  Vec3 origin = fan.from, end = fan.from;
  go(origin, math::wrapped_degrees(fan.way + 180.0f), fan.back);
  go(end, fan.way, fan.length);
  const float aside = std::max(fan.width * 0.5f + 10.0f, 90.0f);
  MenInFan found;
  float least = -1.0f;
  for (int32_t player = side * kShapeMen; player < (side + 1) * kShapeMen; ++player) {
    const PitchPlayer& p = around.on_pitch(player);
    if (player == sight.player || !p.takes_part || (!keeper && player == (side == team.side ? around.keeper : around.their_keeper))) continue;
    const Vec3 soon = plus(p.position, frames, p.velocity);
    if (side != team_of(sight.player) && std::fabs(math::turn(fan.way, direction(fan.from, soon))) > aside) continue;
    if (!in_fan(soon, origin, fan.way, fan.width, fan.back + fan.length, fan.back) && !cross(fan.from, end, p.position, soon)) continue;
    const float squared = level_squared(soon, fan.from);
    if (found.count < kShapeMen) found.men[static_cast<size_t>(found.count++)] = {player, squared};
    if (found.nearest == kNobodyInShape || least > squared) found.nearest = player, least = squared;
  }
  return found;
}

HolderMoment holder_moment(const HolderSight& s, const Holder& he, HolderMemory& memory) {
  const WalkSight& around = *s.around;
  const ShapeSight& team = s.team();
  const PitchMeasures& pitch = team.pitch;
  const Walker& me = s.me();
  const BallPath& ball = *s.ball;
  HolderMoment m;
  m.has_ball = team.holder == he.player;
  m.controls = m.has_ball && !(s.touch.in_a_row <= 2 && (s.touch.place.y > 0.5f || std::fabs(s.touch.velocity.y) > 2.0f));
  ++memory.frames;
  m.with_ball = memory.with_ball = m.has_ball ? memory.with_ball + 1 : 0;
  int32_t from = s.won.known && s.won.side == he.side ? s.won.frame : s.frame;
  if (s.taken_over.known && s.taken_over.side == he.side && s.taken_over.frame > s.won.frame) from = s.taken_over.frame;
  m.since = s.frame - from;
  memory.steady = team.part == 1 && m.has_ball && (me.work == 0 || me.work == 9 || me.work == 10 || s.ball_kmh() < 3.0f) ? memory.steady + 1 : 0;
  m.at_restart = team.part == 3 && !s.restart_played;
  if (memory.luck < 0.0f || memory.frames == 1) memory.luck = s.luck;
  m.luck = memory.luck;
  m.place = he.place, m.velocity = step_if_moves(s.body().velocity, s.body().gait, team.rate), m.facing = s.body().facing;
  m.goal = {static_cast<int32_t>(he.up) != 1 ? -pitch.goal.line : pitch.goal.line, 0.0f, 0.0f};
  m.own_goal = {static_cast<int32_t>(he.up) != -1 ? -pitch.goal.line : pitch.goal.line, 0.0f, 0.0f};
  m.soon = static_cast<int32_t>(team.rate * 0.33333334f + 0.5f);

  // Where he plays it.
  m.ball = team.ball;
  if (m.at_restart) {
    m.ball = s.restart_place;
  } else if (s.ball_cause == kHeldCause) {
    m.ball = he.place;
  } else if (me.work == kGetsPass) {
    const bool as_expected = me.action == kLooksForPass || (!m.has_ball && ((s.touch.kind >= 1 && s.touch.kind <= 3) || s.touch.kind == 16));
    if (!as_expected) m.ball = me.pace == 4 ? s.meets_ball : s.newest_meeting;
  } else if (me.action == kTraps && s.touch_at >= s.played) {
    m.ball = ball.point(s.touch_at - s.played).position;
  } else {
    m.ball = m.has_ball ? ball.point(0).position : s.meets_ball;
  }
  const Vec3& now = ball.point(0).position;
  m.looks = m.facing;
  if (!m.has_ball) {
    if (level_squared(he.place, m.ball) > 1.0f) m.looks = math::wrapped_degrees(direction(he.place, m.ball));
    else if (level_squared(m.ball, now) > 1.0f) m.looks = math::wrapped_degrees(direction(m.ball, now));
    const bool down = ball.bounced || (ball.drop_on_pitch && level_squared(now, m.ball) > level_squared(now, ball.drops.position[0]));
    m.comes_high = m.ball.y > static_cast<float>(team.men[static_cast<size_t>(he.man)].in_air.height) / 100.0f || (ball.drop_on_pitch && !down);
  }

  const float third = static_cast<float>(static_cast<int32_t>(team.rate) / 3);
  if (he.up * he.place.x > 0.0f) {
    const float way = around.kept->to_goal(he.player, he.up), off = std::fabs(math::turn(he.attack, way));
    const float aside = off >= 30.0f ? 1.0f : off <= 0.0f ? 0.0f : off / 30.0f;
    m.way_to_goal = men_in_fan(s, 1 - he.side, {he.place, way, std::sqrt(around.kept->goal_squared(he.player, he.up)), aside * 45.0f + 45.0f, 3.0f}, false, third).count == 0;
  }
  m.way_forward = men_in_fan(s, 1 - he.side, {he.place, he.attack, 100.0f, 60.0f, 6.0f}, false, third).count == 0;
  if (he.up * now.x > 0.0f) {
    const float along = m.ball.x * he.up, across = std::fabs(m.ball.z);
    m.beside_area = along > pitch.penalty_area_x - 2.0f && across > pitch.goal_area_half_width;
    m.wide = pitch.penalty_area_x > along && along > pitch.goal.line * 0.2f && across > pitch.goal_area_half_width + 3.0f;
  }
  uint32_t forwards = 0, up_front = 0;
  for (int32_t n = 0; n < kShapeMen; ++n) {
    const auto role = static_cast<int32_t>(around.shape().roles[static_cast<size_t>(n)]);
    if (!team.men[static_cast<size_t>(n)].on_pitch || role < 6 || role > 9) continue;
    ++forwards;
    up_front += around.shape().places[static_cast<size_t>(n)].x * he.up - 10.0f <= he.up * around.place(team.player(n)).x;
  }
  m.forwards_up = up_front >= 3 || (up_front >= 2 && static_cast<float>(up_front) / static_cast<float>(forwards) > 0.6f);

  if (s.touched_now) memory.turned = false;
  if (memory.wanted < 0.0f) memory.wanted = s.wants_to;
  if (std::fabs(math::turn(math::wrapped_degrees(memory.wanted), math::wrapped_degrees(s.wants_to))) > 0.00000011920929f) memory.wanted = s.wants_to, memory.turned = true;
  return m;
}

}  // namespace pes::match
