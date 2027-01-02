#include "match/walk_sight.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "math/ramp.h"
#include "match/pitch_lines.h"
#include "match/section_reader.h"
#include "match/shape_helpers.h"

namespace pes::match {
using namespace forming;

WalkTuning decode_walk_tuning(std::span<const uint8_t> section) {
  WalkTuning t;
  const auto field = [&](size_t place) {                // the place as the original has it, eight bytes further on than in the section
    SectionReader r(section);
    r.skip((place - 8) / 4);
    return r;
  };
  const auto positive = [&](size_t place, bool& v) {
    int32_t number = 0;
    field(place).read(number), v = number > 0;
  };
  field(388).read(t.sprint_from), field(392).read(t.sprint_from_with_ball), field(524).read(t.deep_midfield), field(576).read(t.ball_later);
  positive(64, t.keeps_last_line), positive(72, t.goes_with_ball), positive(564, t.line_waits), positive(788, t.saves_on_time);
  positive(152, t.minds_offside), positive(776, t.defence_leaves_slowly), positive(804, t.closes_up);
  field(520).read_flags(t.sprints_forward), field(68).read_flags(t.drops_with_line), field(92).read_flags(t.runs_to_side), field(780).read_flags(t.forwards_walk);
  return t;
}

int32_t WalkSight::side_within(int32_t side, const Vec3& there, float metres, int32_t frames, uint32_t left_out) const {
  int32_t count = 0;
  for (int32_t n = 0; n < kShapeMen; ++n) count += (left_out >> n & 1U) == 0 && level_squared(there, expected_place(side * kShapeMen + n, frames)) < metres * metres;
  return count;
}

int32_t WalkSight::count_in_fan(int side, const Vec3& from, float way, float width, float metres, float near, bool keepers) const {
  int32_t count = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t p = side * kShapeMen + n;
    if (!on_pitch(p).takes_part || (!keepers && (side == team->side ? shape().plan_roles[static_cast<size_t>(n)] == Role::none : p == their_keeper))) continue;
    const float squared = level_squared(from, place(p));
    count += squared < metres * metres && squared > near * near && angle(way, direction(from, place(p))) < width * 0.5f;
  }
  return count;
}

int32_t WalkSight::nearest_to(const Vec3& there, int32_t side) const {
  int32_t best = side * kShapeMen;
  float least = 1e9f;
  for (int32_t p = side * kShapeMen; p < (side + 1) * kShapeMen; ++p) {
    const float metres = on_pitch(p).takes_part ? level(place(p), there) : 10000.0f;
    if (least > metres) least = metres, best = p;
  }
  return best;
}

std::pair<int32_t, int32_t> last_two(const WalkSight& s, int side) {
  const float up = side == s.team->side ? s.team->up : -s.team->up;
  std::vector<Keyed> men;
  for (int32_t p = side * kShapeMen; p < (side + 1) * kShapeMen; ++p)
    if (s.on_pitch(p).takes_part) men.push_back({p, up * s.place(p).x});
  sort_by_key(men);
  return {men.size() > 1 ? men[1].man : kNobodyInShape, men.size() > 2 ? men[2].man : kNobodyInShape};
}

bool beyond_line(const WalkSight& s, int man, float metres) { return ahead_of(s.their_line(), s.place(s.player(man)).x, metres, s.team->up); }

Vec3 place_after(const WalkSight& s, int32_t player, int32_t frames) {
  const Walker& he = s.walker(player);
  const Vec3 step = s.expected(player);
  Vec3 place = s.place(player);
  float speed = std::sqrt(step.z * step.z + step.x * step.x);
  if (he.way.count == 0) {
    go(place, math::direction_degrees(step), static_cast<float>(frames) * speed);
    return place;
  }
  const float rate = s.team->rate;
  const std::array<float, 5> of_pace{0.0f, per_frame(5.0f, rate), per_frame(11.0f, rate), per_frame(16.0f, rate), per_frame(28.0f, rate)};
  const float wanted = of_pace[at(he.pace)];
  int32_t next = he.next;
  for (int32_t n = frames / 2; n > 0; --n) {            // two frames at a time
    float gain = of_pace[4] - of_pace[3];
    int32_t in = s.frames(0.3f);
    if (speed < of_pace[2]) gain = of_pace[2] - of_pace[1], in = s.frames(0.15f);
    else if (speed < of_pace[3]) gain = of_pace[3] - of_pace[2];
    if (wanted > speed) speed = gain / static_cast<float>(in) * 2.0f + speed;
    if (next >= he.way.count) continue;
    const float metres = speed * 2.0f;
    const Vec3 point = he.way.point[at(next)];
    const float left = level_squared(place, point);
    const bool passes = left < 0.0009f || metres > left;   // metres against metres squared, as in the original
    go(place, direction(place, point), metres);
    if (passes || level_squared(place, point) < 0.0009f) ++next;
  }
  return place;
}

float offside_line_now(const WalkSight& s, bool for_others) {
  const ShapeSight& t = *s.team;
  const float up = for_others ? -t.up : t.up;
  const int32_t nearest = for_others ? t.other_nearest : t.nearest_to_ball;
  float line = for_others ? t.own_lines().offside : s.their_line();
  if (t.holder < kPlayersOnPitch) return line;
  if (ahead_of(line, t.ball.x, 0.0f, up)) line = t.ball.x;
  if (nearest < kPlayersOnPitch) {
    constexpr int32_t kGetsBall = 5;
    const Walker& he = s.walker(nearest);
    if (he.work == kGetsBall && ahead_of(line, he.way_end.x, 0.0f, up)) line = he.way_end.x;
  }
  return line;
}

float offside_line_soon(const WalkSight& s, int32_t frames) {
  const float up = s.team->up, ball = s.team->ball.x;
  float line = offside_line_now(s);
  const auto [last, second] = last_two(s, 1 - s.team->side);
  if (last < kPlayersOnPitch) {
    const float x = place_after(s, last, frames).x;
    line = ball * up <= up * x ? x : ball;
  }
  if (second >= kPlayersOnPitch) return line;
  const float x = place_after(s, second, frames).x, along = ball * up;
  if (!(along <= up * x || along <= up * line)) return ball;
  return up * x > up * line ? x : line;
}

bool crosses_holder(const WalkSight& s, int man, const Vec3& target, int32_t pace, float room) {
  const ShapeSight& t = *s.team;
  const int32_t me = s.player(man);
  if (t.holder >= kPlayersOnPitch) return false;
  for (const Neighbour& n : s.pitch->near[at(t.holder)][at(t.side)])
    if (n.player == me && n.distance_squared > 36.0f) return false;
  const Vec3 &from = s.place(t.holder), &p = s.place(me);
  Vec3 far = from, beyond = target;
  go(far, math::wrapped_degrees(direction(from, s.walker(t.holder).way_end)), 100.0f);
  const Vec3 step = s.expected(t.holder);
  const float way = direction(p, target), sprint = s.metres_at(12.9f), speed = std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z);
  const float needs = math::ramp_up(speed, s.metres_at(32.7f), sprint * 0.8f) * 7.0f + 3.5f + room;
  go(beyond, math::wrapped_degrees(way), 25.0f);
  const std::optional<Vec3> cross = ways_cross(p, beyond, from, far);
  if (!cross) return false;
  const bool turns = angle(s.moves_to(me), way) > 60.0f;
  const float squared_there = level_squared(from, *cross);
  if (squared_there > square((turns ? 15.0f : 5.0f) + needs)) return false;
  const float own = std::sqrt(level_squared(p, *cross)) / (pace == 4 ? sprint : s.metres_at(22.5f));
  return std::sqrt(squared_there) / sprint <= static_cast<float>(s.frames(turns ? 0.5f : 0.2f)) + own;
}

bool may_run_past(const WalkSight& s, int man, const Vec3& target) {
  const ShapeSight& t = *s.team;
  if (!beyond_line(s, man, -2.2f)) return false;
  if (!t.has_ball && s.men[at(man)].share > 0.5f) return false;
  const Vec3 place = s.place(s.player(man));
  const float way = direction(place, target);
  float limit = beyond_line(s, man, 0.8f) ? 90.0f : 120.0f;
  const float line = offside_line_soon(s, s.frames(1.5f));
  if (t.up * place.x > t.up * line) limit = 90.0f;
  if (!ahead_of(line, target.x, -0.5f, t.up) && limit > angle(s.up_way(), way)) return false;
  if (const int32_t last = beyond_line(s, man, 0.0f) ? kNobodyInShape : last_two(s, 1 - t.side).first; last < kPlayersOnPitch) {
    const Vec3 step = s.expected(last);
    if (s.walker(last).pace <= 1 && s.metres_at(72.0f) >= std::sqrt(step.z * step.z + step.x * step.x)) return false;
    if (angle(s.up_way(), s.moves_to(last)) <= 90.0f) return false;
    const float own = t.up * s.expected(s.player(man)).x;
    if (!(own <= 0.0f || t.up * step.x <= own)) return false;
  }
  return level_squared(place, t.ball) < 729.0f || s.keeper_has_it || t.has_ball;
}

bool joins_attack(const WalkSight& s, int man) {
  const ShapeSight& t = *s.team;
  if (t.has_ball) return true;
  if (t.part != 1 || s.play_frames < 3 * static_cast<int32_t>(t.rate) || s.men[at(man)].share > 0.5f) return false;
  const Seat seat = s.seat(Phase::defending, man);
  if (seat.row == static_cast<int32_t>(ShapeRow::attack)) return true;
  if (t.up * t.ball.x <= -28.0f) return false;
  if (seat.row == static_cast<int32_t>(ShapeRow::defence) && (s.shape().roles[at(man)] != Role::full_back || !outermost_of_row(t, s.shape(), man, true))) return false;
  return t.men[at(man)].task == 0;
}

}  // namespace pes::match
