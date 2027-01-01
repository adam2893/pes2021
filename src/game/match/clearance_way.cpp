#include "match/clearance_way.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_lines.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr float kNone = -1.0f;   // no way found

float apart(float a, float b) { return std::fabs(turn_between(a, b)); }

class Ways {
 public:
  explicit Ways(const ClearanceView& view) : v(view), b(v.board), he(b.players[static_cast<size_t>(v.player)]), attack(v.attack_side > 0.0f ? 90.0f : 270.0f), own(side_of(v.player)) {
    kmh = kmh_from(math::length(he.expected), b.rate);
    const float high = (static_cast<float>(he.height_cm) / 100.0f + static_cast<float>(he.height_cm) / 100.0f) / 3.0f;
    const BallPath& path = b.ball;
    const Vec3& ball = path.point(0).position;
    const bool lands_first = path.bounced || (path.drop_on_pitch && level_squared(ball, v.from) > level_squared(ball, path.drops.position[0]));
    in_air = v.from.y > high || (ball.y > high && path.velocity.y > 0.0f) || (path.peak.y > 3.0f && !lands_first);
  }

  float best() const {
    if (!v.has_ball && in_air) return from_air();
    if (const float way = to_mate(); way >= 0.0f) return way;
    if (const float way = to_corner(); way >= 0.0f) return way;
    return anywhere();
  }
  float without_choice() const;

 private:
  // A sector, seen from `behind` metres behind the place; men whose way crosses its middle line count too.
  struct Sector {
    float length, whole, behind;
  };
  int32_t men(int32_t side, const Vec3& place, float way, const Sector& s) const;
  bool clear(const Vec3& place, float way, const Sector& s) const { return men(own, place, way, s) == 0; }
  bool no_opponent(const Vec3& place, float way, const Sector& s) const { return men(1 - own, place, way, s) == 0; }

  float from_air() const;
  float to_mate() const;
  float to_corner() const;
  float anywhere() const;
  bool open(float way, float whole) const;   // the way along a line

  const ClearanceView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const float attack;
  const int32_t own;
  float kmh = 0;
  bool in_air = false;
};

int32_t Ways::men(int32_t side, const Vec3& place, float way, const Sector& s) const {
  const auto soon = static_cast<float>(static_cast<int32_t>(b.rate) / 6);
  const float aside = std::max(s.whole * 0.5f + 10.0f, 90.0f), far = s.behind + s.length;
  Vec3 behind = place, end = place;
  go(behind, wrapped_sum(way, 180.0f), s.behind);
  go(end, way, s.length);
  int32_t count = 0;
  for (int32_t p = 11 * side; p < 11 * side + 11; ++p) {
    if (p == v.player) continue;
    const BoardPlayer& o = b.players[static_cast<size_t>(p)];
    const Vec3 then = plus(o.place, soon, o.step);
    if (side != own && std::fabs(math::turn(way, direction(place, then))) > aside) continue;
    const float squared = level_squared(then, behind);
    const bool inside = far * far > squared && squared > s.behind * s.behind && s.whole * 0.5f > std::fabs(math::turn(way, direction(behind, then)));
    if (inside || cross(place, end, o.place, then)) ++count;
  }
  return count;
}

// With his head, or before it is down: away from his own goal, and the more ahead the nearer to its middle.
float Ways::from_air() const {
  const float line = b.pitch.goal.line;
  const float home = wrapped_sum(attack, v.attack_side * 180.0f), rolls = math::direction_degrees(b.ball.step(0, b.rate));
  if (apart(rolls, he.facing) < 30.0f && kmh > 15.0f && apart(home, he.facing) < 45.0f) {   // he runs after it to his own goal
    const float z = b.ball.point(0).position.z;
    if (z > 0.0f && he.place.z > 0.0f) return math::wrapped_degrees(0.0f - v.attack_side * 30.0f);
    if (z <= 0.0f && he.place.z <= 0.0f) return math::wrapped_degrees(180.0f - v.attack_side * 30.0f);
  }
  float way = attack;
  if (line > std::fabs(v.from.x)) way = direction({v.attack_side > 0.0f ? -line : line, 0.0f, 0.0f}, v.from);
  const float off = turn_between(attack, way), aside = std::fabs(v.from.z), half = b.pitch.penalty_area_half_width;
  const float most = (1.0f - (aside > 4.0f ? aside < half ? (aside - 4.0f) / (half - 4.0f) : 1.0f : 0.0f)) * 40.0f;
  const float back = (math::table_sine(way + 90.0f, 1.0f) * most) * v.attack_side, turned = std::fabs(off);
  if (turned > most) return way + (std::fabs(back) <= turned - most ? back : v.attack_side * (turned - most));
  const bool at_home = std::fabs(he.place.z) <= half && b.pitch.penalty_area_x <= std::fabs(he.place.x) && std::fabs(he.place.x) <= line && (v.attack_side > 0.0f) == (he.place.x < 0.0f);
  return at_home ? (off >= 0.0f ? 1.0f : -1.0f) * most + attack : way;
}

float Ways::to_mate() const {
  std::array<int32_t, 11> mates;   // the furthest forward first
  for (size_t i = 0; i < mates.size(); ++i) mates[i] = 11 * own + static_cast<int32_t>(i);
  const auto left = [&](int32_t p) { return std::fabs(v.attack_side * b.pitch.goal.line - b.players[static_cast<size_t>(p)].place.x); };
  std::stable_sort(mates.begin(), mates.end(), [&](int32_t p, int32_t q) { return left(p) < left(q); });
  const float most = v.stays_ahead ? 70.0f : v.has_ball ? 120.0f : 90.0f;
  for (const int32_t p : mates) {
    if (p == v.player || p == v.goalkeeper) continue;
    const Vec3& there = b.players[static_cast<size_t>(p)].place;
    const float gains = std::fabs(v.from.x - there.x);
    if ((v.from.x - there.x) * v.attack_side > 0.0f || gains < 25.0f || gains > b.pitch.goal.line) continue;
    const float seen = direction(he.place, there), way = direction(v.from, there);
    if (apart(he.facing, seen) > most || apart(seen, attack) >= 40.0f) continue;
    constexpr Sector kAtFoot{6.0f, 35.0f, 2.0f}, kAhead{30.0f, 35.0f, 20.0f};
    if (!clear(v.from, way, kAtFoot) || (!no_opponent(v.from, way, kAtFoot) && !in_air)) continue;
    Vec3 ahead = v.from;
    go(ahead, way, 20.0f);
    if (no_opponent(ahead, way, kAhead)) return way;
  }
  return kNone;
}

bool Ways::open(float way, float whole) const {
  const Sector foot{6.0f, whole, 2.0f}, further{25.0f, whole, 15.0f};
  if (!clear(v.from, way, foot) || (!no_opponent(v.from, way, foot) && !in_air)) return false;
  Vec3 ahead = v.from;
  go(ahead, way, 15.0f);
  return std::fabs(v.from.z) <= std::fabs(ahead.z) + 5.0f && men(1 - own, ahead, way, further) <= 1;
}

float Ways::to_corner() const {
  const float x = v.attack_side * (b.pitch.goal.line - 5.0f), whole = v.player == v.goalkeeper ? 45.0f : 35.0f, across = v.attack_side * he.place.z, near = b.pitch.goal_area_half_width;
  const float left = direction(v.from, {x, 0.0f, v.attack_side * b.pitch.half_width}), right = direction(v.from, {x, 0.0f, -(v.attack_side * b.pitch.half_width)});
  const auto turns = [&](float way) { return apart(he.facing, way) < 150.0f || in_air; };
  const bool to_left = turns(left) && across > -near && open(left, whole), to_right = turns(right) && near > across && open(right, whole);
  if (to_left && to_right) return apart(attack, left) > apart(attack, right) ? right : left;
  return to_left ? left : to_right ? right : kNone;
}

float Ways::anywhere() const {
  constexpr Sector kNear{6.0f, 20.0f, 1.0f}, kFar{10.0f, 40.0f, 1.0f};
  float best = kNone, least = 180.0f;
  for (int32_t i = 0; i < 20; ++i) {
    const float way = wrapped_sum(wrapped_sum(attack, -90.0f), static_cast<float>(i) * 9.0f);
    if (std::fabs(v.from.z) > b.pitch.penalty_area_half_width && (v.from.z >= 0.0f ? way > 90.0f && way < 270.0f : way < 90.0f || way > 270.0f)) continue;   // not across the pitch
    if (apart(he.facing, way) > (kmh > 20.0f ? 100.0f : 135.0f)) continue;
    if (std::fabs(he.place.z) > b.pitch.goal_area_half_width && angle(way, direction(he.place, {he.place.x, 0.0f, 0.0f})) < 90.0f) continue;
    if (!clear(v.from, way, kNear) || !no_opponent(v.from, way, kFar)) continue;
    if (const float off = apart(attack, way); least > off) best = way, least = off;
  }
  return best;
}

// 0x140979AC0
float Ways::without_choice() const {
  const float side = he.place.z >= 0.0f ? 1.0f : -1.0f, aside = -(v.attack_side * side);
  float way = math::wrapped_degrees(aside * 30.0f + math::wrapped_degrees(attack));
  const auto in_way = [&](const BoardPlayer& o) {
    const float squared = level_squared(o.place, he.place);
    return squared < 12.0f * 12.0f && squared > 0.0f && angle(way, direction(he.place, o.place)) < 45.0f * 0.5f;
  };
  if (std::any_of(b.players.begin(), b.players.end(), in_way)) way = math::wrapped_degrees(way + aside * 47.5f);
  if (is_player(b.owner) || v.from.y < 0.8f) return way;
  // It comes across in the air: he only helps it on.
  const Vec3& velocity = b.ball.velocity;
  const float flies = math::direction_degrees(velocity);
  if (!(angle(flies, 0.0f) < 45.0f || angle(flies, 180.0f) < 45.0f) || (velocity.z >= 0.0f) != (v.from.z >= 0.0f)) return way;
  const auto opponents = b.opponents_of(v.player);
  const bool pressed = std::any_of(opponents.begin(), opponents.end(), [&](const BoardPlayer& o) { return level_squared(v.from, o.place) < 16.0f; });
  const bool to_line = -(b.pitch.goal_area_x - 3.0f) > v.attack_side * v.from.x && std::fabs(v.from.z) > b.pitch.penalty_mark_x && pressed && kmh > 10.0f &&
                       angle(he.facing, attack + 180.0f) < 60.0f;
  const float on = side > 0.0f ? 0.0f : 180.0f;
  return to_line ? turned_towards(on, math::wrapped_degrees(attack + 180.0f), 45.0f) : turned_towards(on, attack, 50.0f);
}

}  // namespace

float clearance_way(const ClearanceView& view) {
  const Ways ways(view);
  const float best = ways.best();
  return best >= 0.0f ? best : ways.without_choice();
}

float best_clearance(const ClearanceView& view) { return Ways(view).best(); }

bool saves_own_goal(const OwnGoalView& v) {
  constexpr int32_t kWaits = 17;   // his task
  const MatchBoard& b = v.board;
  const BallHistory::Touch& touch = v.last_touch;
  if (b.frame == touch.frame || (b.owner != v.player && v.expected != v.player) || v.task == kWaits || v.reaction != 0) return false;
  const bool keeps_goal = v.goalkeeper == v.player;
  if (v.expected == v.player && (!keeps_goal || v.may_use_hands)) return false;
  if (!keeps_goal && v.keeper_claims) return false;
  if (((touch.kind >= 1 && touch.kind <= 3) || touch.kind == 16) && side_of(touch.player) == side_of(v.player)) return false;
  const float line = -v.pitch.goal.line * v.attack_side, post = v.pitch.goal.half_width;
  const int32_t soon = static_cast<int32_t>(b.rate) * 30 / 48;
  return crossing(b.ball.point(0).position, b.ball.point(soon).position, {line, 0, post}, {line, 0, -post}).has_value();
}

}  // namespace pes::match
