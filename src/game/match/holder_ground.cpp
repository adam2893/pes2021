#include "match/holder_ground.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace pes::match {
namespace {

constexpr float kFan = 50.0f, kBeyond = 1000.0f, kFar = 1000.0f;
constexpr int32_t kFalls = 17, kStaysDown = 87;   // kinds of action; the second name is a guess

// `value` from `low` to `high` as 0 to 1.

// The two lines a-b and c-d cross at the share `first` of a-b and `second` of c-d. 0x140A90C20
struct Crossing {
  float first, second;
};
std::optional<Crossing> crossing(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  const float dz = d.z - c.z, dx = d.x - c.x, across = (b.x - a.x) * dz - (b.z - a.z) * dx;
  if (std::fabs(across) < 0.00000011920929f) return {};
  return Crossing{((c.x - a.x) * dz - (c.z - a.z) * dx) / across, ((b.z - a.z) * (c.x - a.x) - (b.x - a.x) * (c.z - a.z)) / across};
}

// The place among the points, 0 to 70.
float index_of(float z, float up) { return std::max(0.0f, std::min(z * up + 35.0f, 70.0f)); }

// 0x1421396E0
Vec3 deepest_between(const DefenceLine& line, float from, float to) {
  const float last = line.last.x * line.up, a = index_of(from, line.up), b = index_of(to, line.up);
  Vec3 found{line.last.x, 0.0f, from};
  float most = last - line.along(from) * line.up;
  if (const float there = last - line.along(to) * line.up; there > most) found.z = to, most = there;
  if (!(std::fabs(b - a) >= 1.0f)) return found;
  const float low = std::min(a, b);
  int32_t i = static_cast<int32_t>(low);
  if (low - static_cast<float>(i) > 0.00000011920929f) ++i;
  for (const int32_t end = static_cast<int32_t>(std::max(a, b)); i < end; ++i) {
    const Vec3& point = line.points[static_cast<size_t>(i)];
    if (const float there = last - line.up * point.x; there > most) most = there, found.z = point.z;
  }
  return found;
}

struct GoalView {
  struct Man {
    int32_t player;
    bool keeper;
    Vec3 place;
    float distance, way;   // from the goal
  };
  Vec3 goal;
  std::array<Vec3, 2> posts;
  std::vector<Man> men;    // the nearest to the goal first
};

// The goal of `side` and who stands before it. 0x142138CF0
GoalView goal_view(const WalkSight& sight, int32_t side) {
  const PitchMeasures& pitch = sight.team->pitch;
  const float up = side == sight.team->side ? sight.team->up : -sight.team->up;
  GoalView view;
  view.goal = {up == -1.0f ? pitch.goal.line : -pitch.goal.line, 0.0f, 0.0f};
  view.posts = {Vec3{view.goal.x, 0.0f, up * pitch.goal.half_width}, Vec3{view.goal.x, 0.0f, -up * pitch.goal.half_width}};
  for (int32_t player = side * kShapeMen; player < (side + 1) * kShapeMen; ++player) {
    const Vec3& place = sight.place(player);
    const float squared = level_squared(view.goal, place);
    if (sight.on_pitch(player).takes_part && squared <= 2500.0f)
      view.men.push_back({player, player == (side == sight.team->side ? sight.keeper : sight.their_keeper), place, std::sqrt(squared), direction(view.goal, place)});
  }
  std::stable_sort(view.men.begin(), view.men.end(), [](const GoalView::Man& a, const GoalView::Man& b) { return a.distance < b.distance; });
  return view;
}

// How free the sight of the goal is from there. 0x142139080
float free_sight(const GoalView& view, const Vec3& from) {
  const float squared = level_squared(view.goal, from);
  if (squared > 2500.0f) return 0.0f;
  float d = direction(from, view.posts[1]) - direction(from, view.posts[0]);
  if (std::fabs(d) > 180.0f) d -= (d >= 0.0f ? 1.0f : -1.0f) * 360.0f;
  const float wide = std::fabs(d);
  if (wide <= 0.0f) return 0.0f;
  float free = wide >= 50.0f ? 1.0f : wide / 50.0f;
  if (free <= 0.0f) return 0.0f;
  for (const GoalView::Man& man : view.men) {
    if (man.distance * man.distance > squared) continue;
    const float way = direction(man.place, from), apart = level_squared(man.place, from), from_goal = level_squared(view.goal, from);
    const float off = std::fabs(math::turn(way, man.way));
    const float near = power(ramp(apart, 0.0f, 2500.0f), 3.0f);
    float closed = 0.0f;
    if (from_goal > man.distance * man.distance) {
      const float narrow = man.keeper ? 15.0f : 10.0f, fan = (90.0f - narrow) * near + narrow;
      closed = off <= 0.0f ? 1.0f : off >= fan ? 0.0f : (off - fan) / (0.0f - fan);
    }
    const float left = power(1.0f - closed * (man.keeper ? 0.4f : 0.2f), 2.5f) * free;
    free = left > 1.0f ? 1.0f : std::max(0.0f, left);
  }
  const float gone = squared <= 625.0f ? 0.0f : squared >= 2500.0f ? 1.0f : (squared - 625.0f) / 1875.0f;
  return std::min(free, 1.0f - gone);
}

// 0x142139410
float behind_line(const DefenceLine& line, const PitchMeasures& pitch, float up, const Vec3& place) {
  const float last = line.last.x * line.up, there = line.along(place.z), open = std::max(0.0f, last - there * line.up);
  const float ahead = open == 0.0f ? 1.0f : (up * place.x - there * up) / open;
  const float deep = line.depth == 0.0f ? 1.0f : (last - there * line.up) / line.depth;
  const float low = std::min(up * line.deepest.x, pitch.goal.line / 3.0f), high = std::min(line.last.x * up, pitch.penalty_area_x - 5.0f), now = up * place.x;
  const float far = low >= now ? 0.0f : now >= high ? 1.0f : (now - low) / (high - low);
  return far * far * ahead * deep;
}

}  // namespace

NearMen near_men(const PitchView& pitch, int32_t side, const Vec3& from) {
  NearMen near;
  for (int32_t player = side * kShapeMen; player < (side + 1) * kShapeMen; ++player) {
    const PitchPlayer& p = pitch.players[static_cast<size_t>(player)];
    if (p.takes_part) near.men[static_cast<size_t>(near.count++)] = {player, level(from, p.position), direction(from, p.position), p.position};
  }
  std::stable_sort(near.men.begin(), near.men.begin() + near.count, [](const NearMan& a, const NearMan& b) { return a.distance < b.distance; });
  return near;
}

// 0x142139650
float DefenceLine::along(float z) const {
  const float at = index_of(z, up);
  const auto n = static_cast<size_t>(at);
  if (n == kPoints - 1) return points[n].x;
  return ((points[n + 1].x - points[n].x) * ((at - static_cast<float>(n)) * 100.0f)) / 100.0f + points[n].x;
}

DefenceLine defence_line(const WalkSight& sight) {
  const ShapeSight& team = *sight.team;
  const float up = team.up, home = sight.home_way();
  const PitchMeasures& pitch = team.pitch;
  DefenceLine line;
  std::vector<std::pair<int32_t, float>> men;   // the last one first
  for (int32_t n = 0; n < kShapeMen; ++n) {
    const int32_t player = (1 - team.side) * kShapeMen + n;
    if (sight.on_pitch(player).takes_part && player != sight.their_keeper) men.emplace_back(player, up * sight.place(player).x);
  }
  if (men.empty()) return line;
  std::stable_sort(men.begin(), men.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  line.last.x = -(up * pitch.goal.line);
  for (const auto& [player, along] : men) {
    const Walker& w = sight.walker(player);
    if (w.action == kFalls || w.action == kStaysDown || w.is_down) continue;
    DefenceLine::Cover cover{player, sight.place(player), home};
    go(cover.behind, math::wrapped_degrees(home - 180.0f), 1.0f);
    const auto covered = [&](const DefenceLine::Cover& other) {
      const float squared = level_squared(cover.behind, other.behind);
      return squared < kFar * kFar && squared > 0.0f && std::fabs(math::turn(direction(other.behind, cover.behind), other.home)) < 100.0f * 0.5f;
    };
    if (std::any_of(line.covers.begin(), line.covers.begin() + line.covers_count, covered)) continue;
    line.covers[static_cast<size_t>(line.covers_count++)] = cover;
    if (cover.behind.x * up > line.last.x * up) line.last = cover.behind;
  }
  line.up = up;
  const float right = math::wrapped_degrees(home + kFan), left = math::wrapped_degrees(home - kFan), last = line.last.x * up, goal = up * pitch.goal.line;
  for (Vec3& point : line.points) {
    const float z = (static_cast<float>(line.count++) - 35.0f) * up;
    const Vec3 from{-goal, 0.0f, z}, to{goal, 0.0f, z};
    point = from;
    for (int32_t n = 0; n < line.covers_count; ++n)
      for (const float way : {right, left}) {
        const Vec3& begins = line.covers[static_cast<size_t>(n)].behind;
        Vec3 ends = begins;
        go(ends, way, kBeyond);
        const std::optional<Crossing> c = crossing(from, to, begins, ends);
        if (!c || !(c->second >= 0.0f)) continue;
        const Vec3 there{from.x + (to.x - from.x) * c->first, 0.0f, z + (z - z) * c->first};
        if (there.x * up > point.x * up) point = there;
      }
    if (const float depth = last - point.x * up; depth > line.depth) line.depth = depth, line.deepest = point;
  }
  std::stable_sort(line.covers.begin(), line.covers.begin() + line.covers_count, [&](const auto& a, const auto& b) { return up == 1.0f ? a.behind.z < b.behind.z : a.behind.z > b.behind.z; });
  float z = -(up * pitch.half_width);
  int32_t before = kNobodyInShape;
  for (int32_t n = 0; n <= line.covers_count; ++n) {
    const bool end = n == line.covers_count;
    const float next = end ? up * pitch.half_width : line.covers[static_cast<size_t>(n)].behind.z;
    const int32_t man = end ? kNobodyInShape : line.covers[static_cast<size_t>(n)].player;
    DefenceLine::Gap& gap = line.gaps[static_cast<size_t>(line.gaps_count++)];
    gap = {n, {before, man}, std::min(z, next), std::max(z, next), {}, 0.0f};
    gap.deepest = deepest_between(line, gap.from, gap.to);
    gap.depth = up * line.last.x - up * line.along(gap.deepest.z);
    z = next, before = man;
  }
  return line;
}

std::array<PlaceWorth, kShapeMen> places_worth(const WalkSight& sight, const DefenceLine& line, const std::array<PlaceWorth, kShapeMen>& before) {
  const ShapeSight& team = *sight.team;
  const PitchMeasures& pitch = team.pitch;
  const GoalView view = goal_view(sight, 1 - team.side);
  std::array<PlaceWorth, kShapeMen> worth = before;
  for (int32_t n = 0; n < kShapeMen; ++n) {
    if (!team.men[static_cast<size_t>(n)].on_pitch) continue;
    const Vec3& place = sight.place(team.player(n));
    PlaceWorth& w = worth[static_cast<size_t>(n)];
    w.forward = (ramp(team.up * place.x, -pitch.goal.line, pitch.goal.line) * 0.2f + 0.0f + 0.0f) / 0.2f;
    w.behind = behind_line(line, pitch, team.up, place);
    w.sight = free_sight(view, place);
    w.all = (1.0f * w.sight + (w.behind * 1.0f + (w.forward * 0.2f + 0.0f))) / (0.2f + 0.0f + 1.0f + 1.0f);
  }
  return worth;
}

}  // namespace pes::match
