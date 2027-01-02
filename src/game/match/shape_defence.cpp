// The shape of a team without the ball: its men stand in the rows that their duties give them (shape_duties.cpp), not in those of the formation.
// Source: PES2021.exe 1.01.00, 0x140681FF0 and what it calls; each function names its own. Results are checked against the original to the last bit.
#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "match/shape_defence.h"
#include "match/shape_helpers.h"
#include "math/ramp.h"

namespace pes::match {
namespace {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

constexpr int32_t row_number(Role role) { return role >= Role::second_striker ? 2 : role >= Role::defensive_midfielder ? 1 : 0; }

bool ball_on_right(const ShapeSight& s) { return s.up * s.ball_across > 0.0f; }

int place_in(const RowList& row, int man) {
  for (int n = 0; n < row.count; ++n)
    if (row.men[at(n)].man == man) return n;
  return kNoMan;
}

// Where the men of a row really are on average; each counts at most four metres away from where the row is. 0x140687820
float where_they_stand(const ShapeSight& s, const TeamShape& shape, int32_t row) {
  const RowPlace& defence = shape.rows[0][0];
  const float middle = row == 0 ? s.own_lines().offside : std::fabs(between(shape.rows[0][1].front, shape.rows[0][1].front, 50.0f) - defence.back) * s.up + shape.stands[0];
  float sum = 0.0f;
  int count = 0;
  for (int i = 0; i < kShapeMen; ++i) {
    if (shape.roles[at(i)] == Role::none || shape.seats[0][at(i)].row != row) continue;
    float x = s.men[at(i)].place.x;
    if (std::fabs(x - middle) > 4.0f) x = sign(x - middle) * 4.0f + middle;
    sum += x, ++count;
  }
  return count == 0 ? shape.rows[0][at(row)].back : sum / static_cast<float>(count);
}

struct Depth {
  std::array<float, kShapeRows> front{}, back{};
};
// While the men are still on their way the block waits for them: it does not go back faster than they do. 0x140687FB0
Depth follow_the_men(const ShapeSight& s, TeamShape& shape) {
  Depth d;
  const auto& rows = shape.rows[0];
  for (size_t r = 0; r < kShapeRows; ++r) d.front[r] = rows[r].front, d.back[r] = rows[r].back;
  shape.stands[0] = where_they_stand(s, shape, 0);
  shape.stands[1] = where_they_stand(s, shape, 1);
  if (!s.in_play || !s.row_follows_men) return d;
  float line = s.up * (s.line_moves ? -15.0f : -4.0f) + shape.stands[0];
  const float behind_ball = s.ball_soon.x - s.up * 6.0f;
  if (!ahead_of(line, behind_ball, 0.0f, s.up)) line = behind_ball;
  if (s.up * line > -5.0f) line = s.up * -5.0f;
  if (ahead_of(line, s.up * rows[0].back, 0.0f, s.up)) return d;
  const float shift = std::fabs(s.up * line - rows[0].back);
  d.back[0] = s.up * line, d.front[0] = rows[0].front + shift;
  for (size_t r = 1; r < kShapeRows; ++r) d.front[r] = rows[r].front + shift, d.back[r] = rows[r].back + shift;
  return d;
}

// Instruction 12: the line drops before an opponent who comes at it near the penalty area. 0x1406855F0
void drop_before_dribbler(const ShapeSight& s, const TeamShape& shape, Depth& d) {
  if (!s.told(12) || (!s.in_play && s.restart != Restart::throw_in)) return;
  const int32_t who = s.holder <= 21 ? s.holder : s.other_nearest;
  if (who > 21) return;
  const float his_way = s.up == -1.0f ? 90.0f : 270.0f, edge = -s.pitch.penalty_area_x, back = shape.rows[0][0].back;
  const float facing = ramp_down(std::fabs(math::turn(s.facing[at(who)], his_way)), 60.0f, 120.0f);
  const float metres = (ramp_up(s.up * s.ball.x, edge - 5.0f, edge) * facing) * 5.0f;
  const float line = back <= edge ? back - metres * 0.5f : std::fmax(edge, std::fmin(s.pitch.goal.line, back - metres));
  d.back[0] = std::min(d.back[0], line);
}

// The men stand in their rows: how far forward each is, and where between the two ends of his row. 0x140682770
class Block {
 public:
  Block(const ShapeSight& sight, const RowLists& lists, TeamShape& shape, ShapePlaces& places) : s(sight), lists(lists), shape(shape), places(places) {}
  void place();

 private:
  const ShapeSight& s;
  const RowLists& lists;
  TeamShape& shape;
  ShapePlaces& places;
  Depth depth;
  std::optional<LateDefenders> late;
  std::array<std::vector<int>, kShapeRows> planned;         // the men of each row by the game plan, from left to right as they stood
  float by_level = 0;                                       // how much of the front row's depth its men use
  float deepest_midfield = -100000.0f, deepest_attack = -100000.0f;   // of the men who do not stand at the back of their row
  int foremost = kNoMan;                                    // the forward who stays up front

  bool anchored() const { return s.anchor && s.tuning.anchor_counts; }
  bool plays(int i) const { return s.men[at(i)].on_pitch && s.roles[at(i)] != Role::none; }
  bool on_left() const { return s.up * s.ball.z >= 0.0f; }
  const RowList& list_of(int i, int32_t row) const { return late && (late->men >> i & 1) != 0 ? late->row : lists[at(row)]; }
  bool as_planned(int32_t row) const { return shape.rows[0][at(row)].men == planned[at(row)].size(); }
  const Vec3& planned_place(int32_t row, int n) const;      // where the man of this seat stood
  void sort_planned();
  void find_deepest();
  void find_foremost();
  float inner_share(int n, int count) const;
  float depth_of(int i, int32_t row, int n, int count) const;
  float depth_beside_anchor(int i, int32_t row, int n, float x) const;
  float across_of(const RowList& list, int32_t row, int n, const Vec3& place) const;
  float lean(int count, int n, const Vec3& place) const;
};

void Block::sort_planned() {
  const ShapePlaces& moved = shape.moved[at(!s.in_play)];
  for (int i = 0; i < kShapeMen; ++i)
    if (shape.plan_roles[at(i)] != Role::none) planned[at(row_number(shape.plan_roles[at(i)]))].push_back(i);
  for (std::vector<int>& row : planned) std::stable_sort(row.begin(), row.end(), [&](int a, int b) { return moved[at(a)].z < moved[at(b)].z; });
}
const Vec3& Block::planned_place(int32_t row, int n) const {
  const std::vector<int>& men = planned[at(row)];
  return shape.moved[at(!s.in_play)][static_cast<size_t>(n) < men.size() ? at(men[at(n)]) : 0];
}

// The men inside the midfield stand deeper when the ball is at the side, most of all those far from it.
float Block::inner_share(int n, int count) const {
  const float share = ramp_up(std::fabs(s.up * s.ball.z), 10.0f, 22.0f);
  if (count <= 2) return share;
  if (on_left()) n = count - n - 1;
  return share * ((static_cast<float>(n) * (0.5f / static_cast<float>(count - 2))) + 0.5f);
}

void Block::find_deepest() {
  for (int i = 0; i < kShapeMen; ++i) {
    if (!plays(i)) continue;
    const int32_t row = row_number(s.roles[at(i)]);
    if (row == 0) continue;
    const RowList& list = lists[at(row)];
    const int n = place_in(list, i);
    if (n == kNoMan) continue;
    const float front = depth.front[at(row)], back = depth.back[at(row)], middle = between(front, back, 50.0f);
    if (row == 2) {
      const bool outside = list.count > 2 && outermost_of_row(s, shape, i, false) && s.attack_level < 4;
      deepest_attack = std::fmax(between(back, front, (outside ? by_level * 0.5f : by_level) * 100.0f), deepest_attack);
    } else if (n != 0 && n != list.count - 1) {
      const float ball = s.up * s.ball.x, behind = middle > ball ? ramp_up(std::fabs(middle - ball), 0.0f, std::fabs(middle - back)) * 0.7f : 0.0f;
      deepest_midfield = std::fmax(between(middle, back, std::fmax(inner_share(n, list.count), behind) * 100.0f), deepest_midfield);
    }
  }
}

void Block::find_foremost() {
  for (int i = 0; i < kShapeMen; ++i) {
    if (!plays(i) || s.roles[at(i)] < Role::second_striker) continue;
    // The original means to look for the one who stands foremost in the formation, but never keeps the best value: the last forward wins.
    foremost = i;
    if (s.told(15, s.player(i)) || lists[2].men_on_pitch <= 1) return;
  }
}

float Block::depth_of(int i, int32_t row, int n, int count) const {
  const float front = depth.front[at(row)], back = depth.back[at(row)];
  const bool named = s.told(15, s.player(i));
  if (row == 2) {
    float share = by_level;
    if (count > 2 && foremost != i && outermost_of_row(s, shape, i, false) && s.attack_level < 4) share = (outermost_of_row(s, shape, i, true) ? 0.2f : 0.65f) * by_level;
    if (named) share = 1.0f;
    const float x = between(back, front, share * 100.0f);
    return foremost == i && s.attack_level != 0 ? std::fmax(-s.pitch.middle, x) : x;
  }
  if (row == 1) {
    const float middle = between(front, back, 50.0f);
    if (n == 0 || n == count - 1) return middle;
    const float x = middle + ((std::fmax(inner_share(n, count), 0.0f) * 100.0f) * (back - middle)) / 100.0f;
    return named ? x + 10.0f : x;
  }
  float x = between(front, back, 100.0f);
  if (named) x += 10.0f;
  if ((s.attack_level == 3 || s.attack_level == 4) && shape.roles[at(i)] == Role::full_back) x += ramp_up(s.up * s.ball.x - s.up * s.own_lines().offside, 25.0f, 35.0f) * 10.0f;
  return x;
}

// With a man who stays before the defence, the others of the row keep the depth they have in the formation.
float Block::depth_beside_anchor(int i, int32_t row, int n, float x) const {
  if (!anchored() || !as_planned(row) || row == 0 || s.told(15, s.player(i))) return x;
  const Extent& planned_row = s.extents[at(row)];
  const float length = std::fabs(planned_row.front - planned_row.back), back = depth.back[at(row)];
  if (length <= 2.5f) return x;
  const float share = planned_row.front > planned_row.back ? ramp_up(planned_place(row, n).x, planned_row.back, planned_row.front) : 0.0f;
  float front = row == 2 ? deepest_attack : deepest_midfield;
  if (row == 1 && length > 3.8f && std::fabs(back - deepest_midfield) < 3.8f) front = back + 3.8f;
  x = between(back, front, share * 100.0f);
  return foremost == i && s.attack_level != 0 && -s.pitch.middle > x ? -s.pitch.middle : x;
}

float Block::across_of(const RowList& list, int32_t row, int n, const Vec3& place) const {
  const Extent& planned_row = s.extents[at(row)];
  const float width = list.right - list.left;
  if (!s.tuning.even_seats || s.tuning.plain_rows) return (list.count <= 1 ? 0.0f : (width / (planned_row.right - planned_row.left)) * (place.z - planned_row.left)) + list.left;
  if (list.count < 2) return width * (s.up * s.ball_across >= 0.0f ? 0.4f : 0.6f) + list.left;
  return (width / static_cast<float>(list.count - 1)) * static_cast<float>(n) + list.left;
}

// Who is neither first nor last of his row leans to the ball.
float Block::lean(int count, int n, const Vec3& place) const {
  const ShapeTuning& t = s.tuning;
  if (!t.leans || n == 0 || n >= count - 1) return place.z;
  const float ball = s.up * s.ball_across, apart = std::fabs(ball - place.z);
  if (!(apart >= t.lean_from)) return place.z;
  float way = apart - t.lean_from;
  const float fades = ramp_down(way, 0.0f, t.lean_fades);
  if (place.z > ball) way *= -1.0f;
  const float by_side = ramp_up(std::fabs(s.up * s.ball.z), 10.0f, s.pitch.half_width - 2.0f), by_distance = ramp_down(std::fabs(s.ball_along - place.x), t.lean_near, t.lean_far);
  return (by_distance * by_side) * ((fades * way) * (t.lean / 100.0f)) + place.z;
}

void Block::place() {
  depth = follow_the_men(s, shape);
  if (s.line_to_ball) depth.back[0] = std::max(depth.back[0], std::fmin(s.up * s.ball.x + 5.0f, std::fmin(-5.0f, shape.rows[0][0].back + 7.0f)));
  drop_before_dribbler(s, shape, depth);
  by_level = ramp_up(static_cast<float>(s.attack_level), 0.0f, 4.0f);
  late = without_late_defenders(s, lists[0].count);
  if (anchored()) sort_planned(), find_deepest();
  find_foremost();

  const Extent& all = s.extents[kShapeRows];
  const float length = all.front - all.back, stretch = s.tuning.plain_rows && length > 0.0f ? (shape.rows[0][2].front - shape.rows[0][0].back) / length : 0.0f;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!plays(i)) continue;
    const int32_t row = row_number(s.roles[at(i)]);
    const RowList& list = list_of(i, row);
    const int n = place_in(list, i);
    if (n == kNoMan) continue;
    Vec3& place = places[at(i)];
    place.x = s.tuning.plain_rows ? depth.back[0] - (all.back - place.x) * stretch : depth_beside_anchor(i, row, n, depth_of(i, row, n, list.count));
    shape.seats[0][at(i)] = {row, static_cast<int8_t>(n)};
    place.z = across_of(list, row, n, place);
    if (row <= 1) place.z = lean(list.count, n, place);
    if (!anchored() || late || !as_planned(row)) continue;
    const Extent& planned_row = s.extents[at(row)];
    const float planned_width = planned_row.right - planned_row.left, width = list.right - list.left;
    if (planned_width * 0.5f <= 0.0f || !(width * 0.5f > 0.0f)) continue;
    const float was = (planned_place(row, n).z - ((planned_width * 50.0f) / 100.0f + planned_row.left)) / (planned_width * 0.5f);
    place.z = (was - (place.z - ((width * 50.0f) / 100.0f + list.left)) / (width * 0.5f)) * (width * 0.5f) + place.z;
  }
  const float pushes = s.line_pushes ? 5.0f : 0.0f;
  shape.line_now = depth.back[0] + pushes;
  shape.midfield_now = between(depth.front[1], depth.back[1], 50.0f) + pushes;
}
}  // namespace

void mirror(RowList& row) {
  const float right = row.left * -1.0f;
  row.left = row.right * -1.0f, row.right = right;
}

RowLists lists_by_duty(const ShapeSight& s, const DefendingRows& rows, TeamShape& shape) {
  RowLists lists;
  for (int i = 0; i < kShapeMen; ++i) {
    const Role role = s.roles[at(i)];
    if (role == Role::none || !s.men[at(i)].on_pitch) continue;
    RowList& list = lists[at(row_number(role))];
    list.men[at(rows.now[at(i)].from_left)] = {static_cast<uint8_t>(i), role, 0.0f};
    ++list.count, ++list.men_on_pitch;
  }
  for (size_t r = 0; r < kShapeRows; ++r) shape.rows[0][r].men = lists[r].count, shape.rows[0][r].men_on_pitch = lists[r].men_on_pitch;
  return lists;
}

void set_row_width(const ShapeSight& s, ShapeRow which, int defenders, RowList& list) {
  const ShapeTuning& t = s.tuning;
  const int row = static_cast<int>(which), n = list.count;
  const float half_width = s.pitch.half_width, box = s.pitch.penalty_area_x, careful = ramp_down(static_cast<float>(s.attack_level), 0.0f, 2.0f);
  const bool goal_kick = !s.in_play && s.restart == Restart::goal_kick;
  float aside = ramp_up(std::fabs(s.ball_side), 6.0f, s.pitch.penalty_area_half_width - 5.0f);
  if (row == 2) {
    if (t.plain_rows) {
      const float width = std::fabs(s.extents[2].left - s.extents[2].right);
      list.left = -((((half_width * 0.55f - width) * (aside * 100.0f)) / 100.0f) + width);
      list.right = list.left + width;
    } else {
      const float least = s.anchor && t.anchor_counts && s.in_play ? std::fmin((s.extents[2].right - s.extents[2].left) * 0.5f, 40.0f) : 7.0f;
      const float half = std::fmax(static_cast<float>(n - 1) * t.gap_least, least);
      list.left = -((((half_width * 0.7f - half) * (aside * 100.0f)) / 100.0f) + half);
      list.right = (half + half) + list.left;
    }
  } else {
    float half = s.pitch.goal_area_half_width + 6.0f;
    if (s.restart != Restart::penalty || s.restart_side == s.side) half = (n >= 5 ? t.width_of_five : n == 3 ? t.width_of_three : n <= 2 ? 10.0f : t.width_of_four) + side_by_compactness(s);
    half -= goal_kick ? t.width_goal_kick : careful * 6.0f;
    if (goal_kick && row == 1 && n == 3) half += -2.0f;
    if (n != 0) {
      const float gap = goal_kick ? t.gap_goal_kick : between(t.gap_least, t.gap_most, careful * 100.0f), width = (static_cast<float>(n - 1) * gap) * 0.5f;
      half = width <= half ? std::fmin(half_width * 0.85f, half) : width;
    }
    // Before its own goal and close to the ball the row stands narrower.
    if (s.in_play || s.restart == Restart::throw_in || s.restart == Restart::free_kick) {
      const float line = s.up * s.own_lines().back, apart = std::fabs(line - s.ball_along);
      const bool kicked_off = s.since_kick_off < static_cast<uint32_t>(s.rate * 7.0f + 0.5f);
      float near_line = (kicked_off ? ramp_down(apart, 12.0f, 24.0f) : ramp_down(apart, 7.0f, 20.0f)) * t.width_near_line;
      if (line > s.ball_along) near_line = t.width_near_line;
      float narrower = std::fmax(near_line, ramp_down(s.ball_along, -box, 10.0f));
      if (s.restart == Restart::free_kick) narrower = std::fmax(0.4f, narrower);
      const bool few = row == 0 && defenders < 4;
      const float edge = few ? 5.0f : 0.0f;
      float out = ramp_up(s.ball_along, edge - (box + 6.0f), edge - 8.0f);
      if (few) out *= 0.6f;
      if (s.restart == Restart::throw_in) out = out <= 1.0f ? std::fmax(0.6f, out) : 1.0f;
      aside = out * aside;
      float share = t.width_share;
      if (s.front_tier <= 0) share += 0.4f;
      else if (s.front_tier == 1) share += 0.25f;
      share = share <= 1.0f ? std::fmax(0.0f, share) : 1.0f;
      half += (((share * half) - half) * ((narrower * (1.0f - aside * 0.6f)) * 100.0f)) / 100.0f;
    }
    const float whole = s.told(11) && (row != 0 || n > 3) ? 1.0f : 0.7f;
    float far = between(half, whole * half_width, aside * 100.0f);
    if (std::fabs(half) > far) far = half;
    if (n <= 3) {
      const float most = n <= 1 ? 0.3f : row == 0 ? (n == 2 ? 0.5f : 0.7f) : n == 2 ? 0.6f : 0.9f;
      aside = aside > most ? most : std::fmax(0.0f, aside);
    }
    list.left = -half - ((far - half) * (aside * 100.0f)) / 100.0f;
    list.right = (half + half) + list.left;
  }
  const float most = half_width - 0.5f;
  if (std::fabs(list.left) > most) list.left = most * sign(list.left);
  if (std::fabs(list.right) > most) list.right = most * sign(list.right);
}

std::optional<LateDefenders> without_late_defenders(const ShapeSight& s, int defenders) {
  if (!s.tuning.late_defenders || (!s.in_play && s.restart_detail == 0)) return {};
  const float line = s.own_lines().back, ball = s.ball.x, edge = s.up >= 1.0f ? -s.pitch.half_width : s.pitch.half_width;
  LateDefenders late;
  int count = 0;
  for (int i = 0; i < kShapeMen; ++i) {
    const ShapeMan& man = s.men[at(i)];
    const Role role = s.roles[at(i)];
    if (!man.on_pitch || (role != Role::centre_back && role != Role::full_back)) continue;
    const float x = man.place.x;
    if ((ahead_of(ball, x, -7.0f, s.up) && ahead_of(line, x, 12.0f, s.up)) || (ahead_of(ball, x, 2.0f, s.up) && ahead_of(line, x, 8.0f, s.up))) continue;
    ++count, late.men |= 1u << i;
    late.row.men[late.row.count++] = {static_cast<uint8_t>(i), role, std::fabs(man.place.z - edge)};
  }
  if (count >= men_of_roles(s, *s.before, ShapeRow::defence)) return {};
  std::stable_sort(late.row.men.begin(), late.row.men.begin() + late.row.count, [](const RowMan& a, const RowMan& b) { return a.across < b.across; });
  late.row.men_on_pitch = late.row.count;
  set_row_width(s, ShapeRow::defence, defenders, late.row);
  if (ball_on_right(s)) mirror(late.row);
  return late;
}

void place_men_in_rows(const ShapeSight& s, const RowLists& lists, TeamShape& shape, ShapePlaces& places) { Block(s, lists, shape, places).place(); }

}  // namespace pes::match
