#include "match/keeper_after_catch.h"

#include <algorithm>
#include <cmath>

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

}  // namespace

// shortcut: everybody counts as on the pitch, as in clearance_way.cpp.
CaughtWay way_after_catch(const MatchBoard& b, int32_t player, float side, int32_t pace, bool begun) {
  const BoardPlayer& he = b.players[static_cast<size_t>(player)];
  if (b.phase != 1) return {he.place, he.place};
  CaughtWay out{.target = begun && b.frame % (static_cast<int32_t>(b.rate) / 2) != 0 ? he.aim : next_place(b, player, side), .look_at = he.place};
  const float attacks = side < 0.0f ? 270.0f : 90.0f, way = direction(he.place, out.target), off = std::fabs(math::turn(way, attacks));
  go(out.look_at, off > 45.0f ? attacks : way, 10.0f);
  if (off <= 30.0f && (pace == 3 || std::fabs(he.place.x) > b.pitch.goal_area_x)) out.pace = 3;
  return out;
}

}  // namespace pes::match
