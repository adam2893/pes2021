#include "match/holder_shot.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/action_groups.h"
#include "match/game_sort.h"
#include "match/holder_eyes.h"

namespace pes::match {
namespace {
constexpr int32_t kFeint = 18, kLooksForPass = 72;                  // kinds of action; the second name is a guess
constexpr int32_t kCurls = 7, kKnuckles = 8, kAirShots = 11, kRises = 33, kDips = 34;   // bits of Abilities::skills; the names are guesses but for the first and the third (probable)
constexpr int32_t kShootsFromFar = 5;                               // of Abilities::computer_styles (probable)
constexpr int32_t kTookDown = 7, kOutOfAir = 16;                    // kinds of touch (guesses)
constexpr uint32_t kCurlZones = 0x1800;                             // ShotZones::zones: level with the penalty area, and the corner for his foot
constexpr float kBallWidth = 0.21737187f;
constexpr float kNoKeeper = 999.0f;

// From 1 at `near` down to 0 at `far`, in the original's order of operations.
float ramp_down(float at, float near, float far) { return near >= at ? 1.0f : at >= far ? 0.0f : (at - far) / (near - far); }

struct Shooter : HolderEyes {
  const AttackImage& image;
  const ShotZones& zones = v.zones;
  const Surroundings& room = v.room();
  const Vec3& place = s.body().position;
  bool high = m.ball.y > static_cast<float>(s.his().height) * 0.8f / 100.0f;
  int32_t keeper = around.their_keeper;

  // The goalkeeper lies, or is busy with something else than standing.
  bool keeper_beaten() const { return keeper != kNobodyInShape && (around.walker(keeper).is_down || !on_his_feet(around.walker(keeper).action)); }
  // Who keeps the goal by his role, also if he is not on the pitch any more. It is asked of the own team's roles, which makes no difference as long as both have him first.
  int32_t first_keeper() const {
    const auto& roles = around.shape().roles;
    return static_cast<int32_t>(std::find(roles.begin(), roles.end(), Role::none) - roles.begin()) % kShapeMen;
  }
  float keeper_to(const Vec3& target) const { return keeper == kNobodyInShape ? kNoKeeper : level_squared(body(keeper).position, target); }   // squared
  bool from_air() const { return high && zones.in_air(); }
  // Where he looks, turned a little to the side of his better foot if the other is weak.
  float looks_by_foot() const {
    const float looks = math::wrapped_degrees(m.looks);
    return s.his().weak_foot >= 3 ? looks : math::wrapped_degrees(looks + (s.his().left_footed ? -20.0f : 20.0f));
  }
  // The distance between him and the ball as it is now, with its height.
  float from_ball() const {
    const Vec3 d = s.ball->point(0).position - he.place;
    return std::sqrt((d.y * d.y + d.x * d.x) + d.z * d.z);
  }
  // Nobody but the keeper is on the way of the shot, up to such a share of it. 0x14211FAF0
  bool is_open(const Vec3& target, float share) const {
    Vec3 to = m.ball;
    go(to, direction(m.ball, target), share);
    return nobody({m.ball, direction(m.ball, to), level(m.ball, to), 3.0f, 10.0f}, 0);
  }
  // None of the others is at him on that side. The original takes the distance for a square here: it looks as far as 6.25 m.
  bool has_side_free(float way) const {
    const auto side = static_cast<size_t>(others);
    for (int32_t i = 0; i < v.space.near_count[side]; ++i) {
      const Surroundings::Other& other = room.others[static_cast<size_t>(v.space.near[side][static_cast<size_t>(i)].player % kShapeMen)];
      if (other.distance > 6.25f) break;
      if (off(way, other.way) < 100.0f) return false;
    }
    return true;
  }
  bool is_crowded() const { return !m.has_ball && (room.within[0] >= 2 || room.within[1] >= 3); }

  // One of the two corners of the goal, the better one. 0x14211F090
  Vec3 corner() const {
    const float line = static_cast<int32_t>(he.up) != 1 ? -pitch.goal.line : pitch.goal.line, half = pitch.goal.half_width;
    const bool on_line = half >= std::fabs(m.ball.z) && along(m.ball) >= pitch.goal.line - 3.0f;
    const float aside = half / 3.0f * ramp_down(static_cast<float>(team.front_tier), 0.0f, 6.0f), inside = half - kBallWidth;
    struct Corner { Vec3 at; float worth = 0; };
    std::array<Corner, 2> corners;
    for (size_t n = 0; n < 2; ++n) corners[n].at = {on_line ? line + he.up : line, pitch.goal.height * 0.5f, n == 0 ? inside * (he.up * -0.75f) - aside : (he.up * 0.75f) * inside - aside};
    for (Corner& c : corners) {
      const float way = direction(m.ball, c.at), line_x = pitch.goal.line * he.up, post = half * he.up;
      if (!(direction(m.ball, {line_x, 0.0f, post}) <= way && way <= direction(m.ball, {line_x, 0.0f, -post}))) continue;
      const float metres = level(m.ball, c.at);
      c.worth = 1.0f;
      if (men_in_fan(s, others, {m.ball, math::wrapped_degrees(way), metres, 60.0f, 1.0f}, true, static_cast<float>(around.frames(0.4f))).count != 0) {
        const Vec3 there = soon(others * kShapeMen + first_keeper(), around.frames(0.2f));
        if (const auto foot = beside(m.ball, c.at, there); foot && level_squared(there, m.ball) >= 4.0f) c.worth = level(there, *foot) / half / level(m.ball, *foot);
      }
      if (is_open(c.at, metres * 2.0f / 3.0f)) c.worth += 0.3f;
      const float turns = ramp_down(off(way, m.looks), 60.0f, 135.0f);
      c.worth *= turns * turns;
    }
    game_sort(corners.data(), 2, [](const Corner& a, const Corner& b) { return a.worth < b.worth; });
    return corners[0].at;
  }

  // 0x14211FE20
  int32_t straight(const Vec3& target) const {
    const float way = direction(place, target), gap = keeper_to(target), turned = off(m.looks, way), looks = looks_by_foot();
    bool free = true;
    if (!from_air() && room.room <= Room::little) free = has_side_free(way) && !is_crowded();
    if (zones.can_shoot()) {
      if (off(way, looks) > 90.0f - zones.angle - ramp(zones.metres, zones.near_metres - 5.0f, zones.near_metres) * 20.0f) return 0;
      if (!m.has_ball && keeper_beaten()) return 0;
      bool at_once = gap > 144.0f;
      if (!m.has_ball) {
        const HolderSight::Touch& touch = s.touch;
        if (s.his().skill(kAirShots) && off(math::direction_degrees(s.ball->step(0, rate)), direction(m.ball, {m.goal.x, 0.0f, 0.0f})) > 70.0f) at_once = true;
        if ((touch.kind >= 1 && touch.kind <= 3) || touch.kind == kOutOfAir) {
          if (touch.feint == 3 || touch.feint == 4) {
            at_once = true;
          } else if (s.ball_kmh() >= 30.0f) {
            const float aside = off(direction(place, m.ball), math::direction_degrees(touch.velocity));
            if (aside < 30.0f) return 0;
            at_once = at_once || aside < 85.0f;
          }
        }
        if (free && m.way_to_goal && zones.metres > 11.0f && touch.kind == kTookDown) return 0;
      }
      if (!at_once && free && zones.metres > 11.0f &&
          men_in_fan(s, others, {m.ball, direction(m.ball, target), 8.0f, 60.0f, 2.0f}, true, static_cast<float>(whole_rate >> 1)).count == 0) return 0;   // he can go nearer
      if (!is_open(target, level(m.ball, target) * 0.5f)) return 0;
      return m.ball.y > 0.7f && zones.metres < 8.0f && s.percent < 65 ? 5 : 1;
    }
    if (!zones.near_enough()) {
      if (!is_open(target, level(m.ball, target) / 3.0f) || from_ball() < 0.81f || gap < 625.0f) return 0;
    } else {
      if (m.way_to_goal) return 0;
      const bool from_far = s.his().computer(kShootsFromFar);
      if (free) {
        if (!from_far && ((!m.has_ball && !keeper_beaten() && !s.his().skill(kAirShots)) || gap < 49.0f)) return 0;
      } else if (others_before_him(way, 180.0f, 5.0f, 0, false) == 0) {
        return 0;
      }
      if (pitch.penalty_area_x > along(m.ball) && !s.his().skill(kKnuckles) && !s.his().skill(kDips) && !s.his().skill(kRises) && !from_far) return 0;
      if (from_ball() < 0.36f || off(looks, to_goal(he.player)) > 60.0f - zones.angle || !is_open(target, level(m.ball, target) * 2.0f / 3.0f)) return 0;
    }
    return s.his().skill(kKnuckles) && m.has_ball && turned < 15.0f && !(s.his().skill(kRises) || s.his().skill(kDips)) && s.percent < 10 ? 4 : 1;
  }
  // 0x142120E60
  int32_t from_side(const Vec3& target) const {
    const float way = direction(place, target), turned = off(m.looks, way), looks = looks_by_foot(), wide = s.his().weak_foot >= 3 ? 200.0f : 60.0f, gap = keeper_to(target);
    if (from_air() || turned > 90.0f) return 0;
    const bool free = room.room != Room::none || ((room.within[0] == 0 || has_side_free(direction(place, m.ball))) && !is_crowded());
    if (free && !m.has_ball) return 0;
    const float third = level(m.ball, target) / 3.0f;
    if (zones.can_shoot())
      return off(way, looks) <= wide - ramp(zones.metres, zones.near_metres - 5.0f, zones.near_metres) * 20.0f && (!free || zones.metres <= 15.0f || gap >= 25.0f) && is_open(target, third);
    if (!zones.near_enough()) return is_open(target, third) && from_ball() >= 0.81f && gap >= 400.0f;
    if (gap > zones.metres * zones.metres || gap > 100.0f) return 1;
    if (m.way_to_goal || !is_open(target, third) || from_ball() < 0.64f || turned > 60.0f) return 0;
    const float finishing = static_cast<float>(s.his().finishing) + (s.his().skill(kRises) || s.his().skill(kDips) ? 15.0f : 0.0f);
    const float hard = (ramp(zones.angle, ShotZones::kFirstAside, ShotZones::kLastAside) * 0.5f + ramp(zones.metres, ShotZones::kAsideNear, ShotZones::kAsideFar) * 0.5f) + ramp(turned, 30.0f, 90.0f) * 0.2f;
    return hard <= ramp(finishing, 80.0f, 105.0f) && wide * 0.5f >= off(way, looks);
  }
  // With a curl round the keeper, from the side of his foot. 0x14211FBF0
  bool curls(const Vec3& target) const {
    if (image.plan != AttackPlan::middle_shot && image.plan != AttackPlan::curve_shot && !s.his().skill(kCurls)) return false;
    if (!m.has_ball || !(zones.metres >= 0.0f) || (zones.zones & kCurlZones) == 0 || off(m.looks, direction(place, target)) > 90.0f) return false;
    const auto edge = [&](float side) { return direction(m.ball, {he.up * pitch.goal.line, 0.0f, pitch.goal_area_half_width * side}); };
    const float a = edge(1.0f), b = edge(-1.0f);
    if (!(m.looks < std::min(a, b) || std::max(a, b) < m.looks)) return false;
    const float turns = math::turn(m.looks, direction(m.ball, target));
    return s.his().weak_foot == 3 || (turns < 0.0f && s.his().left_footed) || (turns > 0.0f && !s.his().left_footed);
  }
  // The corner of it. 0x14211F930
  Vec3 far_corner() const {
    Vec3 at{};
    go(at, he.up == 1.0f ? 90.0f : 270.0f, pitch.goal.line);
    const bool right = math::turn(he.attack, m.looks) < 0.0f ? he.up >= 0.0f : -he.up >= 0.0f;
    at.y = (pitch.goal.height + pitch.goal.height) / 3.0f, at.z = (pitch.goal.half_width - kBallWidth * 3.0f) * (right ? 1.0f : -1.0f);
    return at;
  }
  // Over the keeper, who is far before his goal. 0x142120BD0
  bool lobs(const Vec3& middle) const {
    if (off(direction(m.ball, middle), direction(place, m.ball)) > 60.0f || zones.away > Range::middle || zones.metres < 10.0f) return false;
    for (int32_t player = others * kShapeMen; player < (others + 1) * kShapeMen; ++player)
      if (from_goal(player) < 64.0f) return false;
    if (keeper == kNobodyInShape || level_squared(m.ball, body(keeper).position) < 64.0f) return false;
    const float out = from_goal(keeper), half = zones.metres * 0.5f;
    return (out > 81.0f && out > half * half) || in_fan(body(keeper).position, m.ball, direction(m.ball, middle), 60.0f, zones.metres / 3.0f, 0.0f);
  }

  // The ball comes to him, and it is no moment to shoot.
  bool has_to_wait() const {
    const float from_him = level_squared(m.ball, m.goal), to_ball = around.kept->to_ball(he.player);
    if (image.plan != AttackPlan::pass_from_goal && !m.comes_high && (off(direction(m.ball, m.goal), to_ball) > 120.0f || from_him > 400.0f)) return true;
    if (!high && s.me().action == kLooksForPass) return true;
    if (from_him > 225.0f && off(to_goal(he.player), to_ball) > 70.0f && std::sqrt(nearest(he.player, others).distance_squared) > 7.0f) return true;
    return m.comes_high && off(direction(place, m.ball), math::direction_degrees(s.ball->step(0, rate))) < 60.0f && off(direction(place, s.ball->point(0).position), direction(place, m.ball)) > 60.0f;
  }
  // With the plan to shoot from the middle he does it as soon as he sees the goal.
  bool sees_goal() const {
    if (image.plan != AttackPlan::middle_shot || m.way_to_goal || !(zones.straight_on() || zones.can_shoot() || room.within[0] >= 2)) return false;
    if (zones.far_metres < zones.metres || level_squared(s.ball->point(0).position, he.place) <= 0.81f) return false;
    const float near = ramp_down(zones.metres, zones.near_metres, zones.far_metres), wide = s.his().weak_foot >= 3 ? near * 60.0f + 100.0f : near * 30.0f + 50.0f;
    return wide > off(looks_by_foot(), to_goal(he.player)) && v.worth[static_cast<size_t>(he.man)].behind > 0.1f;
  }
  HolderAnswer answer() const {
    const Vec3 now = s.ball->point(0).position;
    if (!(along(now) > 0.0f) || s.me().action == kFeint || (!zones.in_range() && !keeper_beaten())) return {};
    if (!m.has_ball && has_to_wait()) return {};
    if (image.turn < 30.0f && image.free && image.on_way == 0 && zones.metres >= 16.0f) return {};
    Vec3 target = corner();
    int32_t how = 0;
    if ((zones.metres < 20.0f && zones.angle < 40.0f && keeper_beaten()) || (zones.metres >= 0.0f && (zones.zones & 1) != 0) || from_air() || image.plan == AttackPlan::pass_from_goal) how = 1;
    else if (!m.has_ball && !m.comes_high && off(direction(m.ball, target), m.looks) > 100.0f) return {};
    else if (sees_goal()) how = 1;
    else if (zones.straight_on()) how = straight(target);
    else if (image.plan != AttackPlan::curve_shot) how = from_side(target);
    if (team.front_tier >= 2)
      if (const Vec3 corner = far_corner(); curls(corner)) target = corner, how = 3;
    if (team.front_tier >= 3) {
      Vec3 middle{};
      go(middle, he.up == 1.0f ? 90.0f : 270.0f, pitch.goal.line);
      if (lobs(middle)) target = middle, how = 2;
    }
    if (how == 0) return {};
    return {.does = HolderAnswer::Does::shot, .how = how, .at = target};
  }
};
}  // namespace

HolderAnswer shot(const HolderView& view, const AttackImage& image) { return Shooter{{view}, image}.answer(); }

}  // namespace pes::match
