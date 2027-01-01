#include "match/keeper_after_catch.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/pitch_math.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr float kStep = 4.0f;   // metres ahead of him that he looks for his next place
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }

struct Neighbour { int32_t player = -1; float squared = 0; };
Neighbour nearest_opponent_of(const MatchBoard& b, int32_t player) {
  const int32_t first = 11 * (1 - side_of(player));
  Neighbour out;
  for (int32_t p = first; p < first + 11; ++p)
    if (const float far = level_squared(b.players[static_cast<size_t>(player)].place, b.players[static_cast<size_t>(p)].place); out.player < 0 || far < out.squared) out = {p, far};
  return out;
}

// The nearest team mate with nobody within 10 m of him; below 0: none.
int32_t free_mate(const MatchBoard& b, int32_t player) {
  const int32_t first = 11 * side_of(player);
  Neighbour out;
  for (int32_t p = first; p < first + 11; ++p) {
    if (nearest_opponent_of(b, p).squared < 100.0f) continue;
    if (const float far = p == player ? 1e9f : level_squared(b.players[static_cast<size_t>(player)].place, b.players[static_cast<size_t>(p)].place); out.player < 0 || far < out.squared) out = {p, far};
  }
  return out.player;
}

Vec3 next_place(const MatchBoard& b, int32_t player, float side) {
  const Vec3& place = b.players[static_cast<size_t>(player)].place;
  const float edge = -(b.pitch.penalty_area_x + 1.0f), wide = b.pitch.penalty_area_half_width - 1.0f;   // along his attack, and to both sides
  const auto inside = [&](Vec3 at) {
    if (std::fabs(at.z) > wide) at.z = wide * sign(at.z);
    return at;
  };
  if (const Neighbour other = nearest_opponent_of(b, player); other.squared < 9.0f) {
    const float his = b.players[static_cast<size_t>(other.player)].place.z;
    return inside({place.x, place.y, place.z <= his ? place.z - 2.0f : place.z + 2.0f});
  }
  if (const int32_t mate = free_mate(b, player); mate >= 0) {
    Vec3 at = place;
    go(at, math::wrapped_degrees(direction(place, b.players[static_cast<size_t>(mate)].place)), kStep);
    if (side * at.x > edge) at.x = edge * side;
    return inside(at);
  }
  Vec3 at{edge <= place.x * side + kStep ? edge * side : side * kStep + place.x, place.y, place.z};
  if (std::fabs(at.z) > b.pitch.goal_area_half_width) at.z -= sign(at.z) * 2.0f;
  return at;
}

// He keeps his front to the other goal, unless he goes more or less there.
Vec3 looks_ahead(const Vec3& place, float side, const Vec3& target) {
  const float attacks = side < 0.0f ? 270.0f : 90.0f, way = direction(place, target);
  Vec3 at = place;
  go(at, std::fabs(math::turn(way, attacks)) > 45.0f ? attacks : way, 10.0f);
  return at;
}

}  // namespace

// shortcut: everybody counts as on the pitch, as in clearance_way.cpp.
CaughtWay way_after_catch(const MatchBoard& b, int32_t player, float side, int32_t pace, bool begun) {
  const BoardPlayer& he = b.players[static_cast<size_t>(player)];
  if (b.phase != 1) return {he.place, he.place};
  CaughtWay out{.target = begun && b.frame % (static_cast<int32_t>(b.rate) / 2) != 0 ? he.aim : next_place(b, player, side)};
  out.look_at = looks_ahead(he.place, side, out.target);
  if (std::fabs(math::turn(direction(he.place, out.target), side < 0.0f ? 270.0f : 90.0f)) <= 30.0f && (pace == 3 || std::fabs(he.place.x) > b.pitch.goal_area_x)) out.pace = 3;
  return out;
}

CaughtWay way_by_stick(const MatchBoard& b, int32_t player, float side, float way, bool sprints) {
  const BoardPlayer& he = b.players[static_cast<size_t>(player)];
  const Vec3& place = he.place;
  for (const float axis : {0.0f, 90.0f, 180.0f, 270.0f}) if (std::fabs(way - axis) < 0.1f) way = axis + 0.1f;   // never quite along a line
  if (std::fabs(way - 360.0f) < 0.1f) way = 359.9f;
  // Kept from the original although it looks unintended: the edge has a sign and is compared with a distance, so that the front of the area stops him at one end of the pitch only.
  const float edge = (b.pitch.penalty_area_x + 1.0f) * -side, wide = (b.pitch.penalty_area_half_width - 1.0f) * sign(place.z);
  float share = 1.0f;
  if (std::fabs(edge) + 1.0f <= std::fabs(place.x)) {
    const float x = math::table_sine(way, kStep);
    float z = math::table_sine(way + 90.0f, kStep);
    if (edge > std::fabs(place.x + x)) share = std::fabs(std::fabs(place.x - edge) / x), z *= share;
    if (std::fabs(place.z + z) > std::fabs(wide)) share *= std::fabs(std::fabs(place.z - wide) / z);
  } else if (saves_or_picks_up(he.action)) {
    share = 0.0f;
  } else {   // outside, or nearly: back towards his goal
    const float back = side * 90.0f + 180.0f, off = math::turn(math::wrapped_degrees(back), way);
    if (std::fabs(off) > 20.0f) way = sign(off) * 20.0f + back;
  }
  CaughtWay out{.target = place, .pace = sprints ? 4 : 2};
  go(out.target, math::wrapped_degrees(way), share * kStep);
  out.look_at = looks_ahead(place, side, out.target);
  return out;
}

void keep_in_area(CaughtWay& way, const Vec3& place, float side, const PitchMeasures& pitch) {
  constexpr float kInside = 2.0f;
  const float wide = pitch.penalty_area_half_width - kInside;
  const Vec3 to{-side * std::max(std::min(-side * way.target.x, pitch.goal.line - kInside), pitch.penalty_area_x + kInside), way.target.y, std::clamp(way.target.z, -wide, wide)};
  if (to.x == way.target.x && to.z == way.target.z) return;
  way.target = to;
  const float squared = level_squared(place, to);
  if (way.pace == 0 && squared > 0.04f) way.pace = squared <= 1.0f ? 1 : 2;
}

}  // namespace pes::match
