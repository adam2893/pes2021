// The whole shape of a team in one frame. Source: PES2021.exe 1.01.00, 0x1405EC600 and what it calls by itself.
#include "match/shape_frame.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "math/ramp.h"
#include "match/ball_motion.h"
#include "match/body_height.h"
#include "match/game_sort.h"
#include "match/shape_attack.h"
#include "match/shape_defence.h"
#include "match/shape_helpers.h"

namespace pes::match {
namespace {
using namespace forming;
using math::ramp_up;

constexpr int kStrongInAir = 15, kTargetStyle = 3;   // playing styles; what they are called is a guess

// How high he gets with his head. 0x140A6DF00
float head_height(const ShapeMan& man) {
  const float reach = jump_height(static_cast<float>(man.in_air.height), man.in_air.jump, kBallRadius * 0.5f);
  return man.has_style(kStrongInAir) ? reach + 0.2f : reach;
}
}  // namespace

Vec3 keeper_place(const ShapeSight& s) {
  const float line = s.pitch.goal.line, half = 0.5f * line, area = -s.pitch.penalty_area_x, goal = -(s.up * line);
  const float straight = s.up > 0.0f ? 90.0f : 270.0f;
  float way = direction({goal, 0, 0}, s.ball);
  if (const float aside = math::turn(straight, way); std::fabs(aside) > 40.0f) way = math::wrapped_degrees(way + aside * 0.1f);
  // How far from the goal he comes, in half widths of the goal; but never beside it.
  const float x = s.up * s.ball.x, without = s.has_ball ? 1.0f : 0.66000003f;
  float out = 0.5f;
  if (3.0f - s.pitch.penalty_area_x > x) out = 0.5f;
  else if (-half > x) out = (ramp_up(x, area, -half) * 100.0f * 0.5f / 100.0f + 0.5f) * without;
  else if (0.0f > x) out = (ramp_up(x, -half, 0.0f) * 100.0f * 0.5f / 100.0f + 1.0f) * without;
  else out = ramp_up(x, 0.0f, half) * 100.0f * (s.has_ball ? 4.5f : 0.5f) / 100.0f + 1.5f;
  const float post = s.pitch.goal.half_width;
  float metres = post * out;
  const float across = way + 90.0f;
  if (std::fabs(math::table_sine(across, metres)) > post) metres = std::fabs(post / math::table_sine(across, 1.0f));
  float ahead = math::table_sine(way, metres);
  if (1.0f > ahead * s.up) ahead = s.up;
  return {goal + ahead, 0.0f, math::table_sine(across, metres) + 0.0f};
}

void choose_sent_forward(const ShapeSight& s, TeamShape& shape) {
  if (!s.needs_goals) { shape.sent_forward = kNobodyInShape; return; }
  if (!s.in_play) shape.sent_forward = kNobodyInShape;
  if (shape.sent_forward < kPlayersOnPitch) return;
  int best = kNoMan;
  float highest = 0;
  const auto compare = [&](int man) {
    const float height = head_height(s.men[at(man)]);
    const bool alike = std::fabs(height - highest) <= 0.05f && best != kNoMan;
    if (alike ? s.men[at(man)].in_air_listed.heading > s.men[at(best)].in_air_listed.heading : height > highest) highest = height, best = man;
  };
  const auto may_go = [&](int man) { return s.men[at(man)].on_pitch && !s.told(8, s.player(man)); };
  for (const int32_t man : s.plan_forwards)
    if (man >= 0 && man < kShapeMen && may_go(man)) compare(man);
  if (best == kNoMan) {
    const bool enough_stay = shape.row(Phase::attacking, ShapeRow::defence).men_on_pitch > 1;
    for (int i = 0; i < kShapeMen; ++i) {
      const ShapeMan& man = s.men[at(i)];
      const Role role = shape.roles[at(i)];
      if (!may_go(i) || (role != Role::centre_back && role != Role::full_back)) continue;
      const AerialAbility& a = man.in_air_listed;
      if (man.has_style(kStrongInAir) || enough_stay || a.height >= 175 || a.jump >= 80 || a.heading >= 80) compare(i);
    }
  }
  if (best != kNoMan) shape.sent_forward = s.player(best);
}

void choose_best_target(const ShapeSight& s, TeamShape& shape) {
  shape.best_target = kNobodyInShape;
  if (!s.needs_goals && s.instructions[1] != 0) return;
  std::vector<Keyed> men;
  for (int i = 0; i < kShapeMen; ++i) {
    const ShapeMan& man = s.men[at(i)];
    const Role role = shape.roles[at(i)];
    const bool counts = s.needs_goals ? shape.sent_forward == s.player(i) || role >= Role::centre_midfielder : role == Role::centre_forward || role == Role::attacking_midfielder;
    if (!man.on_pitch || !counts) continue;
    const float key = static_cast<float>(man.in_air.height) + static_cast<float>(man.in_air.jump) + static_cast<float>(man.in_air.heading);
    men.push_back({i, man.has_style(kTargetStyle) ? key + 30.0f : key});
  }
  game_sort(men.data(), static_cast<int32_t>(men.size()), [](const Keyed& a, const Keyed& b) { return a.key < b.key; });
  if (!men.empty()) shape.best_target = s.player(men.front().man);
}

void place_team(ShapeSight& s, DefendingRows& duties, TeamShape& shape) {
  const size_t slot = s.in_play ? 0 : 1;
  ShapePlaces places = shape.moved[slot];
  s.roles = shape.roles;
  s.extents = extents_of(shape.formation[slot], shape.roles);
  place_rows(s, shape);
  const RowLists lists = row_lists(s, shape.moved[slot], shape);
  place_sides(s, shape);
  choose_sent_forward(s, shape);
  choose_best_target(s, shape);
  if (s.phase == Phase::attacking) place_attack(s, lists, shape, places);
  else place_defence(s, duties, shape, places);

  const float up = s.up, limit = s.lines[at(1 - s.side)].offside, last_line = s.lines[at(1 - s.side)].back;
  for (size_t i = 0; i < places.size(); ++i) {
    Vec3& place = places[i];
    place = within(place, s.pitch, 1.0f);
    float x = place.x * up;   // on the pitch
    if (x * up > limit * up) x = limit;
    if (s.part == 3 && x * up > last_line * up - 2.0f) x = last_line - (up + up);
    if (s.phase == Phase::attacking && s.restart == Restart::goal_kick) {
      if (place.x < 15.0f) x = place.x * up;
      else if (x * up < 15.0f) x = up * 15.0f;
    }
    place = within({x * up, up * place.y * up, up * place.z * up}, s.pitch, 1.0f);
    shape.moved[slot][i] = shape.roles[i] == Role::none ? keeper_place(s) : scaled(place, up);
  }
}

}  // namespace pes::match
