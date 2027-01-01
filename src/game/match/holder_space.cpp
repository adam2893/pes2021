#include "match/holder_space.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"

namespace pes::match {
namespace {
constexpr int32_t kHurt = 87, kLooksForPass = 72, kTurnsWithBall = 13;   // kinds of action; the last two names are guesses
constexpr int32_t kLostBall = 14;            // a kind of touch (a guess)
constexpr int32_t kAllPressed = 6;           // HolderSight::user_order
constexpr int32_t kSecondHalf = 3, kSecondExtraHalf = 7;
constexpr uint64_t kLongShots = 1ull << 39 | 1ull << 33 | 1ull << 8;   // bits of the skills; which these three are is open
constexpr float kFirstAside = 15.0f, kLastAside = 40.0f;               // degrees: the limits of ShotZones::aside
constexpr float kAsideNear = 16.0f, kAsideFar = 22.0f;                 // metres: those of `away` when he is not straight before the goal

bool lies(const Walker& w) { return (w.action >= 15 && w.action <= 17) || w.stumbles; }
float squared(const Vec3& d) { return (d.y * d.y + d.x * d.x) + d.z * d.z; }
float way_between(float a, float b) { return std::fabs(math::turn(a, b)); }
bool in_corner(const Vec3& ball, const Vec3& from, float way, float width, float metres) {
  return squared(ball - from) <= metres * metres && way_between(way, direction(from, ball)) <= width * 0.5f;
}
// He cannot go for the ball now. 0x140A6E450, 0x140A6E0F0, 0x140A6E3C0, 0x140A6E4B0
bool is_busy(const Walker& w) { return saves_or_picks_up(w.action) || (w.action >= 73 && w.action <= 76) || (w.action >= 79 && w.action <= 89) || lies(w) || w.action == 11 || w.action == 12; }

// How many of the others are at him, and how many are on their way.
struct Pressure {
  int32_t near = 0, coming = 0;
};
Pressure pressure(const HolderSight& s, const Holder& he, const HolderMoment& m, const Surroundings& mine) {
  const WalkSight& around = *s.around;
  Pressure p;
  const float aside = level(he.place, s.team().ball), own_part = aside <= mine.circles[0] ? std::max(0.0f, aside) : mine.circles[0];
  for (int32_t other = (1 - he.side) * kShapeMen; other < (2 - he.side) * kShapeMen; ++other) {
    const PitchPlayer& q = around.on_pitch(other);
    const Walker& w = around.walker(other);
    if (!q.takes_part || is_busy(w)) continue;
    const float distance = level(q.position, m.ball);
    if (distance > 1.5f && w.action == kTurnsWithBall) continue;
    if (distance < 2.0f && way_between(around.kept->to_ball(he.player), around.pitch->bearing[static_cast<size_t>(he.player)][static_cast<size_t>(other)]) > 135.0f) continue;
    const float rest = distance - own_part, way = direction(q.position, m.ball);
    p.near += mine.circles[0] > rest && way_between(q.facing, way) < 90.0f;
    if (!(mine.circles[1] > rest)) continue;
    p.coming += s.kmh(other) > 5.0f && way_between(around.moves_to(other), way) < 90.0f;
  }
  return p;
}
// None of his team's men in the field is between there and the own goal.
bool nobody_behind(const HolderSight& s, const HolderMoment& m, float way) {
  for (int32_t n = 0; n < kShapeMen; ++n) {
    const PitchPlayer& p = s.around->on_pitch(s.team().player(n));
    if (!p.takes_part || s.around->shape().plan_roles[static_cast<size_t>(n)] == Role::none) continue;
    const float squared = level_squared(p.position, m.ball);
    if (squared < 100.0f * 100.0f && squared > 0.0f && way_between(way, direction(m.ball, p.position)) < 160.0f * 0.5f) return false;
  }
  return true;
}
// The ball comes to the own goal within half a second.
bool goes_into_own_goal(const HolderSight& s, const Vec3& own_goal) {
  const float half = s.team().pitch.goal.half_width;
  for (int32_t i = 1; i < 30; ++i)
    if (cross(s.ball->point(i - 1).position, s.ball->point(i).position, {own_goal.x, 0.0f, half}, {own_goal.x, 0.0f, -half})) return true;
  return false;
}
// 0x140699960
bool others_press(const HolderSight& s, const Holder& he, const HolderMoment& m, const Surroundings& mine) {
  const ShapeSight& team = s.team();
  const PitchMeasures& pitch = team.pitch;
  const HolderSight::Touch& touch = s.touch;
  if (s.user_order == kAllPressed) return true;
  if (!m.has_ball && ((touch.kind >= 1 && touch.kind <= 3) || touch.kind == 16) && touch.side == he.side) return false;
  const Pressure others = pressure(s, he, m, mine);
  const float along = he.up * m.ball.x, from_goal = level_squared(m.ball, m.own_goal);
  if (along > 0.0f || along > 30.0f - pitch.goal.line) return false;
  const bool gets_it = team.receiver == he.player;
  if (!m.has_ball && (!gets_it || (way_between(s.around->moves_to(he.player), he.attack) >= 90.0f && way_between(s.body().facing, he.attack) >= 90.0f))) {
    const float home = from_goal < 900.0f ? direction(m.ball, m.own_goal) : math::wrapped_degrees(he.attack + 180.0f);
    if (others.near > 2 && nobody_behind(s, m, home)) return true;
  }
  if (from_goal >= 900.0f && 5.0f - pitch.penalty_area_x <= along) return false;
  const float height = static_cast<float>(team.men[static_cast<size_t>(he.man)].in_air.height) / 100.0f;
  if (!m.has_ball && others.near >= 1 && ((m.ball.y > 0.5f && s.ball->point(0).position.y > height * 0.9f) || m.comes_high)) return true;
  if (s.me().action == kLooksForPass) return true;
  const float from_flag = level_squared(m.ball, {(m.ball.x >= 0.0f ? 1.0f : -1.0f) * pitch.goal.line, 0.0f, (m.ball.z >= 0.0f ? 1.0f : -1.0f) * pitch.half_width});
  if ((from_flag < 225.0f && others.near >= 2) || (from_flag < 100.0f && others.near >= 1)) return true;
  const bool in_own_area = std::fabs(he.place.z) <= pitch.penalty_area_half_width && std::fabs(he.place.x) >= pitch.penalty_area_x && std::fabs(he.place.x) <= pitch.goal.line &&
                           (static_cast<int32_t>(he.up) == 1 ? he.place.x < 0.0f : he.place.x >= 0.0f);
  if (from_goal >= 400.0f && !in_own_area) return false;
  if (others.near >= 1 || others.coming >= 2) {
    if (m.has_ball ? m.with_ball > static_cast<int32_t>(team.rate) : !gets_it) return true;
    if (touch.side == he.side && ((touch.kind >= 6 && touch.kind <= 7 && !touch.by_somebody) || (touch.kind >= 9 && touch.kind <= 14))) return true;
    if (touch.kind == kLostBall && touch.detail >= 1 && touch.detail <= 2) return true;
  }
  if ((m.comes_high && others.coming >= 1 && m.ball.y > height + 0.1f) || others.near >= 2) return true;
  if (touch.by_somebody && touch.by_side == he.side) return false;
  return s.around->kept->goal(-he.up).ball_squared < 25.0f || (!m.has_ball && goes_into_own_goal(s, m.own_goal));
}
}  // namespace

void look_around(HolderSpace& space, const HolderSight& s, const Holder& he, const HolderMoment& m) {
  const WalkSight& around = *s.around;
  const ShapeSight& team = s.team();
  const int32_t ahead = std::max(static_cast<int32_t>(team.rate * 0.2f + 0.5f), m.soon);
  const Vec3 here{he.place.x, 0.0f, he.place.z};
  space.me = he.man, space.near = {}, space.near_count = {};
  const auto add = [&](int32_t player, const Vec3& place) {
    const auto side = static_cast<size_t>(team_of(player));
    space.near[side][static_cast<size_t>(space.near_count[side]++)] = {player, level_squared(here, place)};
  };
  const TeamLines& lines = team.own_lines();
  const float line = team.pitch.goal.line, back = std::min(line / -3.0f, he.up * lines.back), front = std::max(line / 3.0f, he.up * lines.front);
  for (int32_t n = 0; n < kShapeMen; ++n) {
    Surroundings& r = space.men[static_cast<size_t>(n)];
    const int32_t player = team.player(n);
    const PitchPlayer& p = around.on_pitch(player);
    if (!p.takes_part) {
      r = {.place = r.place, .circles = r.circles};
      continue;
    }
    const bool me = player == he.player;
    r.known = true, r.place = me ? here : plus(p.position, static_cast<float>(ahead), p.velocity);
    if (!me) add(player, r.place);
    const float along = he.up * r.place.x, deep = along <= back ? 1.0f : along >= front ? 0.0f : (along - front) / (back - front);
    r.circles[0] = (deep + deep) + 2.0f, r.circles[1] = r.circles[0] * 1.3f + r.circles[0], r.circles[2] = (r.circles[0] + r.circles[0]) + r.circles[1];
    r.within = {};
    for (int32_t k = 0; k < kShapeMen; ++k) {
      const int32_t other = (1 - he.side) * kShapeMen + k;
      Surroundings::Other& o = r.others[static_cast<size_t>(k)] = {};
      const PitchPlayer& q = around.on_pitch(other);
      if (!q.takes_part || lies(around.walker(other)) || around.walker(other).action == kHurt) continue;
      o.counts = true;
      o.frames = static_cast<int32_t>(static_cast<float>(ahead) * (me ? ramp(level(q.position, p.position), 2.0f, 5.0f) : 1.0f));
      o.place = plus(q.position, static_cast<float>(o.frames), q.velocity), o.distance = level(r.place, o.place), o.way = direction(r.place, o.place);
      for (size_t c = 0; c < 3; ++c) r.within[c] += r.circles[c] > o.distance;
    }
    r.room = r.within[0] != 0 ? Room::none : r.within[1] != 0 ? Room::little : r.within[2] != 0 ? Room::some : Room::plenty;
    if (me) {
      if (r.within[1] >= 2) r.room = Room::none;
      else if (r.within[2] >= 3 && r.room >= Room::some) r.room = Room::little;
    }
    const auto now = static_cast<size_t>(r.room);
    for (size_t k = 0; k < 4; ++k) r.frames[k] = (now == 3 ? k == 3 : k >= now && k < 3) ? r.frames[k] + 1 : 0;
  }
  for (int32_t k = 0; k < kShapeMen; ++k) {
    const int32_t other = (1 - he.side) * kShapeMen + k;
    if (around.on_pitch(other).takes_part) add(other, space.mine().others[static_cast<size_t>(k)].place);
  }
  for (size_t side = 0; side < 2; ++side)
    std::stable_sort(space.near[side].begin(), space.near[side].begin() + space.near_count[side], [](const PassWay::Near& a, const PassWay::Near& b) { return a.distance < b.distance; });
}

ShotZones shot_zones(const HolderSight& s, const Holder& he, const Vec3& ball) {
  const PitchMeasures& pitch = s.team().pitch;
  ShotZones z;
  z.near_metres = ramp(static_cast<float>(s.men[static_cast<size_t>(he.player)].finishing), 70.0f, 99.0f) * 3.0f + 18.0f, z.far_metres = ((s.men[static_cast<size_t>(he.player)].skills & kLongShots) != 0 ? 1.0f : 0.0f) * 3.0f + 24.0f;
  const float line = static_cast<int32_t>(he.up) != 1 ? -pitch.goal.line : pitch.goal.line, posts = pitch.goal.half_width;
  if (posts >= std::fabs(ball.z)) {
    z.metres = std::fabs(pitch.goal.line - ball.x * he.up), z.angle = 0.0f, z.aside = Range::near;
  } else {
    const Vec3 post{line, 0.0f, (ball.z < 0.0f ? -1.0f : 1.0f) * posts};
    z.metres = std::sqrt(squared(post - ball)), z.angle = way_between(he.attack, direction(ball, post));
    z.aside = z.angle <= kFirstAside ? Range::near : z.angle > kLastAside ? Range::out : Range::middle;
  }
  if (ball.x * he.up < 0.0f) {
    z.aside = z.away = Range::out;
  } else {
    const bool straight = z.aside == Range::near;
    z.away = (straight ? z.near_metres : kAsideNear) >= z.metres ? Range::near : (straight ? z.far_metres : kAsideFar) >= z.metres ? Range::middle : Range::far;
  }
  // Of the thirteen zones only these are ever asked for: right before the goal, level with the penalty area's side, and the corner from which his weaker foot would shoot.
  const float back = math::wrapped_degrees(he.attack + 180.0f), area = pitch.penalty_area_half_width;
  const float corner_side = s.men[static_cast<size_t>(he.player)].left_footed ? 1.0f : -1.0f;
  const bool before = in_corner(ball, {line, 0.0f, 0.0f}, back, 180.0f, 11.0f);
  const float middle = (pitch.goal.line - area * 0.5f) * he.up, half = area * 0.5f;
  const bool strip = ball.x > middle - half && middle + half > ball.x && std::fabs(ball.z) < posts;
  const bool corner = in_corner(ball, {he.up * pitch.goal.line, 0.0f, corner_side * he.up * posts}, math::wrapped_degrees(back + corner_side * 15.0f), 30.0f, area);
  z.zones = static_cast<uint32_t>(before) | static_cast<uint32_t>(strip) << 11 | static_cast<uint32_t>(corner) << 12;
  return z;
}

ShotZones shot_zones_of(const HolderSight& s, int32_t player, int32_t frames) {
  const ShapeSight& team = s.team();
  Holder he{.player = player, .man = player % kShapeMen, .side = team_of(player), .up = team_of(player) == team.side ? team.up : -team.up};
  he.attack = he.up > 0.0f ? 90.0f : 270.0f;
  const PitchPlayer& p = s.around->on_pitch(player);
  return shot_zones(s, he, plus(p.position, static_cast<float>(frames), p.velocity));
}

bool has_chance(const HolderSight& s, const Holder& he, const HolderMoment& m, const ShotZones& zones) {
  if (!zones.straight_on()) return false;
  const int32_t rate = static_cast<int32_t>(s.team().rate);
  const PitchPlayer& me = s.body();
  const float squared = level_squared(plus(me.position, static_cast<float>(rate / 3), me.velocity), m.goal);
  if (!(squared < 900.0f)) return false;
  const Vec3 from = s.ball->point(rate / 3).position;
  if (men_in_fan(s, 1 - he.side, {from, math::wrapped_degrees(direction(from, m.goal)), level(from, m.goal), 60.0f, 5.0f}, false, static_cast<float>(rate >> 1)).count == 0) return true;
  return zones.near_metres * zones.near_metres > squared && (m.comes_high || way_between(me.facing, direction(me.position, m.goal)) < (m.has_ball ? 90.0f : 60.0f));
}

bool is_pressed(const HolderSight& s, const Holder& he, const HolderMoment& m, const HolderSpace& space, const Mates& mates) {
  if (others_press(s, he, m, space.mine())) return true;
  const auto lanes = [&](Lane lane) { return mates.lanes[static_cast<size_t>(lane)]; };
  return s.team().pitch.goal.line * -2.0f / 3.0f > he.up * m.ball.x && space.mine().within[0] != 0 && lanes(Lane::open) + lanes(Lane::wide) + lanes(Lane::empty) == 0;
}

AttackStage attack_stage(AttackStage before, const HolderSight& s, const Holder& he, const HolderMoment& m, const ShotZones& zones) {
  const PitchMeasures& pitch = s.team().pitch;
  const int32_t rate = static_cast<int32_t>(s.team().rate);
  if (before == AttackStage::before_goal || (zones.can_shoot() && way_between(he.facing, he.attack) < 100.0f)) return AttackStage::before_goal;
  if (before == AttackStage::near_goal || he.up * m.ball.x > pitch.penalty_area_x || zones.far_metres + 10.0f > zones.metres) return AttackStage::near_goal;
  if (before == AttackStage::goes_forward || s.haste >= 2) return AttackStage::goes_forward;
  const auto before_him = [&](float metres, float width, float back, int32_t frames) { return men_in_fan(s, 1 - he.side, {he.place, he.attack, metres, width, back}, false, static_cast<float>(frames)).count; };
  if (before_him(pitch.goal.line + pitch.goal.line, 60.0f, 3.0f, 0) == 0) return AttackStage::goes_forward;
  const bool late = (s.period == kSecondHalf && s.minute >= 40) || (s.period == kSecondExtraHalf && s.minute >= 10);
  if (late && s.goals[static_cast<size_t>(he.side)] < s.goals[static_cast<size_t>(1 - he.side)]) return AttackStage::goes_forward;
  if (before_him(100.0f, 90.0f, 5.0f, rate / 3) <= 1) return AttackStage::goes_forward;
  return s.daring >= 3 || s.team().instructions[0] != 1 || 2 * rate <= m.since ? AttackStage::builds_up : AttackStage::keeps_ball;
}

bool ShotZones::in_range() const { return metres >= 0.0f && ((zones & 1) != 0 || (away < Range::out && aside < Range::out)); }
bool ShotZones::near_enough() const { return in_range() && away <= Range::middle; }
bool ShotZones::can_shoot() const { return in_range() && away <= Range::near; }
bool ShotZones::straight_on() const { return in_range() && aside == Range::near; }

}  // namespace pes::match
