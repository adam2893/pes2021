#include "match/way_plan.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/pitch_math.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr bool watches_while(int32_t action) { return action == 3 || action == 5 || action == 6; }                       // 0x140A6E540
constexpr bool moves_only(int32_t action) { return action == 0 || action == 2 || action == 3; }                          // 0x140A6E1E0
constexpr bool glides(int32_t a) { return watches_while(a) || a == 73 || a == 74 || (a >= 87 && a <= 89); }               // 0x140A6E130, name probable

// A smooth line through the corners of a way.
class Bend {
 public:
  explicit Bend(const WayPlan& way) : count_(static_cast<size_t>(way.corners)), corner_(way.corner) {
    for (size_t i = 0; i + 1 < count_; ++i) long_[i] = level(corner_[i + 1], corner_[i]), total_ = long_[i] + total_;
    leads_[0] = math::unit(corner_[1] - corner_[0]), leads_[count_ - 1] = math::unit(corner_[count_ - 1] - corner_[count_ - 2]);
    if (way.arrives_by >= 0.0f) {
      Vec3 lead;
      go(lead, way.arrives_by, 1.0f), leads_[count_ - 1] = math::unit(lead);
    }
    if (count_ == 3) leads_[1] = math::unit(math::unit(corner_[2] - corner_[1]) - math::unit(corner_[0] - corner_[1]));
  }
  float share(size_t corner) const { return corner == 0 ? 0.0f : corner + 1 >= count_ ? 1.0f : long_[0] / total_; }
  float metres(size_t from) const { return long_[from]; }
  Vec3 at(float share) const {
    if (share == 0.0f) return corner_[0];
    if (!(share < 1.0f)) return corner_[count_ - 1];
    const float way = share * total_;
    size_t i = 0;
    float before = 0;
    while (way > long_[i] + before) before += long_[i], ++i;
    const float t = (way - before) / long_[i], t2 = t * t, t3 = t2 * t, l = long_[i];
    const auto one = [&](float a, float b, float la, float lb) {
      const float cube = ((a * 2.0f + b * -2.0f) + la * l) + lb * l, squares = ((a * -3.0f + b * 3.0f) + (la * l) * -2.0f) + (lb * l) * -1.0f;
      return ((t2 * squares + t3 * cube) + t * (la * l)) + a;
    };
    const Vec3 &a = corner_[i], &b = corner_[i + 1], &la = leads_[i], &lb = leads_[i + 1];
    return {one(a.x, b.x, la.x, lb.x), one(a.y, b.y, la.y, lb.y), one(a.z, b.z, la.z, lb.z)};
  }

 private:
  size_t count_;
  std::array<Vec3, 3> corner_, leads_;
  std::array<float, 2> long_{};
  float total_ = 0;
};

// 0x140A76920: he is at the end of his way. Otherwise, close to a point between, he turns to the next one.
bool arrives(WayPlan& way, const WayWalker& he, const Vec3& rest, float stops) {
  const WayPoints points = way_points(way);
  const Vec3& to = points.point[static_cast<size_t>(way.at)];
  const bool last = way.at == points.count - 1;
  float near = stops;
  if (!last) {
    const float kmh = kmh_from(std::sqrt(he.expected.z * he.expected.z + he.expected.x * he.expected.x), he.rate);
    near = watches_while(he.action) ? std::min(math::ramp_up(kmh, 8.0f, 12.5f) * 0.2f + 0.3f, near) : std::max(math::ramp_up(kmh, 8.0f, 18.5f) + 0.4f, near);
  }
  const float metres = level(he.place, to);
  bool there = near > metres;
  if (!there && !last && points.count > 2 && math::length(he.expected) > (100.0f / (he.rate * 32.7f)) * 0.5f) {
    // he has gone past it
    const Vec3& from = points.point[static_cast<size_t>(way.at == 0 ? points.count - 1 : way.at - 1)];
    const float sees = direction(he.place, to);
    there = std::fabs(turn_between(direction(from, to), sees)) > 20.0f && std::fabs(turn_between(sees, direction(he.place, points.point[static_cast<size_t>(way.at + 1)]))) < 10.0f;
  }
  if (!there) return false;
  if (!last) {
    ++way.at;
    return false;
  }
  if (!((metres < 0.1f ? 135.0f : 60.0f) > angle(math::direction_degrees(he.expected), direction(he.place, to)))) return false;
  // Somebody who is to receive the ball, a goalkeeper who keeps his place, and somebody who waits, end it more exactly.
  const bool receives = he.work == 5 && watches_while(he.asked);
  if (!receives && he.work != 63 && (he.work != 17 || he.style < 4 || he.style > 6)) return true;
  return square((he.place.z + rest.z) - to.z) + square((he.place.x + rest.x) - to.x) < (receives ? 0.25f : 0.0225f);
}

Vec3 on_ground(const Vec3& v) { return {v.x, 0.0f, v.z}; }
bool same_place(const Vec3& a, const Vec3& b) { return a.x == b.x && a.z == b.z; }

}  // namespace

WayPoints way_points(const WayPlan& way) {
  WayPoints out;
  if (way.corners < 2) return out;
  const Bend bend(way);
  const int32_t corners = way.corners, each = (20 - corners) / (corners - 1);
  int32_t left = 19 - corners, most = 0;
  for (int32_t i = 0; i < corners; ++i) {
    const auto n = static_cast<size_t>(i);
    Vec3 kept = bend.at(bend.share(n));
    out.point[static_cast<size_t>(out.count++)] = kept;
    if (i + 1 >= corners || left == 0) continue;
    most += each;
    const float metres = bend.metres(n), way_on = direction(kept, way.corner[n + 1]);
    if (!(metres > 3.0f)) continue;
    int32_t parts = 2;
    while (metres / static_cast<float>(parts) > 1.5f) ++parts;
    parts = std::min(parts - 1, most);
    const float part = (bend.share(n + 1) - bend.share(n)) / static_cast<float>(parts);
    for (int32_t k = 1; k < parts; ++k) {
      const Vec3 p = bend.at(static_cast<float>(k) * part + bend.share(n));
      if (!(std::fabs(turn_between(way_on, direction(kept, p))) > 2.0f)) continue;
      out.point[static_cast<size_t>(out.count++)] = kept = p;
      if (--left == 0) break;
    }
  }
  return out;
}

void plan_way(WayPlan& way, const WayWalker& he, const WayWish& wish) {
  const bool on_a_way = way.corners != 0;
  if (!on_his_feet(he.action) && on_his_feet(he.before)) way = {.end = wish.work != 3 && he.work != 4 ? way.end : Vec3{}};   // in play (step 22 of the match)
  Vec3 target = he.place;
  int32_t pace = 3;
  if (on_his_feet(wish.action) && wish.action != 0) {
    const auto last = static_cast<size_t>(std::max(wish.corners - 1, 0));
    if (wish.corners != 0 && (on_a_way || level_squared(he.place, wish.corner[last]) >= (wish.work <= 1 || wish.work == 63 ? 1.0f : 0.09f))) {
      const bool same = way.corners != 0 && same_place(way.corner[0], wish.corner[0]) && same_place(way.end, wish.corner[last]);
      if (!same || !moves_only(he.action)) way = {.corners = wish.corners, .corner = wish.corner, .at = 1, .end = on_ground(wish.corner[last]), .pace = 3, .arrives_by = wish.arrives_by};
      target = way.end;
    } else {
      if (way.at > 2 && !glides(wish.action)) way = {};
      target = wish.target;
    }
    pace = wish.pace;
  }

  const bool to_the_end = wish.sharp == 0 && way.corners != 0 && way.at == way_points(way).count - 1;
  const Vec3 rest = to_the_end ? Vec3{} : he.stops;
  const float stops = std::max(math::length(rest), 0.075f), metres = level(he.place, target);
  const auto ends = [&] { way = {.end = on_ground(target)}; };
  const auto begins = [&] {
    way = {};
    if (square(he.place.y - target.y) + level_squared(he.place, target) < 0.0001f) return;
    way.corners = 2, way.corner = {on_ground(he.place), on_ground(target), Vec3{}}, way.at = 1, way.end = on_ground(target), way.pace = 3;
  };
  if (way.corners != 0) {
    if (pace == 0) ends();
    else if (level(way.end, target) > stops * 0.5f) metres < 0.05f ? ends() : begins();
    else if (arrives(way, he, rest, stops)) ends();
  } else {
    if (metres < 0.00000011920929f) way.end = on_ground(he.place);
    if (metres > 0.1f && metres > stops) begins();
  }
  if (way.corners == 0 || wish.action == 0) return;
  if (pace != 0 || wish.work == 1 || wish.work == 17) way.pace = pace;   // otherwise he keeps the one he has
  way.watches = watches_while(wish.action);
}

Vec3 next_point(const WayPlan& way) { return way.corners == 0 ? way.end : way_points(way).point[static_cast<size_t>(way.at)]; }

Vec3 stop_offset(const PlayerMovement& motion, const PlayerBody& body, const WayPlan& way, const Vec3& expected, int32_t action, float rate) {
  Vec3 offset;
  float heading = math::direction_degrees(expected);
  const MoveState state = motion.state;
  if ((action == 2 || action == 3 || action == 74) && static_cast<int32_t>(state) < 24) {
    float metres = motion.memory.stop_way;
    if (state == MoveState::entering) {
      const float share = math::ramp_up(kmh_from(math::length(mean_step(body, 1)), rate), 5.0f, 22.0f);
      metres = share + share;
    } else if (state == MoveState::standing || state == MoveState::turning_on_the_spot || state == MoveState::standing_differently) {
      metres = math::length(mean_step(body, 1));
    } else if (state == MoveState::stopping_run || state == MoveState::stopping_walk) {
      metres = motion.memory.limit == 0.0f ? 0.0f : (1.0f - std::min(1.0f, motion.memory.time / motion.memory.limit)) * motion.memory.stop_way;
    } else if (state == MoveState::starting) {
      heading = motion.facing;
    }
    go(offset, math::wrapped_degrees(heading), metres);
  } else if (moves_only(action) || runs_with_ball(action) || glides(action)) {
    if (way.corners != 0) heading = direction(motion.position, next_point(way));
    go(offset, math::wrapped_degrees(heading), std::min(2.4f, math::length(expected) * 28.0f));
  }
  return offset;
}

}  // namespace pes::match
