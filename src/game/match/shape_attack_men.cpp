// The shape of a team that has the ball, second half: full backs who go forward, the first pass from the back, and everybody forward when goals are needed.
// Source: PES2021.exe 1.01.00, 0x14067B640 and what it calls; shape_attack.h names each step. Results are checked against the original to the last bit.
#include <algorithm>
#include <cmath>
#include <utility>

#include "match/game_sort.h"
#include "match/shape_attack.h"
#include "match/shape_helpers.h"
#include "math/angle.h"
#include "math/ramp.h"

namespace pes::match {
namespace {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

// Who touched the ball last, or else who is nearest to it; 0 to 21, or nobody.
int32_t man_at_ball(const ShapeSight& s) { return s.has_ball_now <= 21 ? s.has_ball_now : s.nearest_to_ball; }

int others_on_pitch(const ShapeSight& s) {
  return static_cast<int>(std::count_if(s.others.begin(), s.others.end(), [](const ShapeOther& o) { return o.on_pitch; }));
}

// The side on which a full back goes forward: away from the ball, or the side of the ball while its man turns away from that line. 1 or -1 for the
// side he does not come from.
float closed_side(const ShapeSight& s, int32_t last_time) {
  const float side = s.up * s.ball_across >= 0.0f ? -1.0f : 1.0f;
  const int32_t man = man_at_ball(s);
  if (man > 21 || s.target <= 21 || !s.at_ball.can_turn) return side;
  const float facing = s.facing[at(man)];
  const float goes = std::fabs(math::turn(facing, math::wrapped_degrees(s.at_ball.runs_to))) < 10.0f ? facing : s.at_ball.wants_to;
  const auto line_on_side_of = [&](float z) { return math::direction_degrees(Vec3{0.0f, 0.0f, (s.pitch.half_width + 10.0f) * sign(z) - s.ball_across}); };
  const float line = line_on_side_of(s.ball_across);
  const float man_off = std::fabs(math::turn(goes, line)), ball_off = std::fabs(math::turn(s.at_ball.ball_way, line));
  const bool stays = last_time <= 21 && line == line_on_side_of(s.of(last_time).place.z);   // he has gone on this side already
  const float off = (stays ? 10.0f : 0.0f) + 120.0f;
  const bool near_middle = ((ramp_up(static_cast<float>(s.attack_level), 2.0f, 3.0f) * 10.0f) + 13.0f) + (stays ? 1.0f : 0.0f) > s.ball_side;
  return near_middle && man_off > off && ball_off > off ? side * -1.0f : side;
}

// The others go forward or back with a man who leaves his place, the more the nearer they are to his way; no farther than the other team's back row.
// 0x14067AF70
void shift_along(const ShapeSight& s, ShapePlaces& places, int man, float from, float to, float z) {
  // The metre is taken off along the pitch, whichever way the team attacks; so does the original.
  const float limit = (others_on_pitch(s) <= 1 ? s.own_lines().front : s.lines[at(1 - s.side)].back) - 1.0f;
  for (int k = 0; k < kShapeMen; ++k) {
    Vec3& place = places[at(k)];
    if (!s.men[at(k)].on_pitch || k == man) continue;
    const float x = s.up * place.x, gap = x - from, near = std::fabs(x - to);
    if (!(std::fabs(gap) > near && near > 0.0f)) continue;
    float there = between(x, std::fabs(gap) * sign(gap) + to, ramp_down(std::fabs(s.up * place.z - z), 12.0f, 15.0f) * 100.0f);
    if (s.up * there > limit * s.up) there = limit;
    if (std::fabs(there) > s.pitch.goal.line) there = s.pitch.goal.line * sign(there);
    place.x = s.up * there;
  }
}

// With a spare man at the back a full back goes up to the other team's back row.
void go_up_to_line(const ShapeSight& s, ShapePlaces& places, int man) {
  if (s.told(8, s.player(man))) return;
  const float last = s.lines[at(1 - s.side)].offside, start = last - s.up * 25.0f;
  const float more = s.attack_level >= 3 ? 3.0f : s.attack_level <= 1 ? -3.0f : 0.0f;
  float there = ((start + last) * 0.5f) - ((4.0f - more) * s.up);
  if (((s.up * start) + 10.0f) + more > s.up * there) there = ((more + 10.0f) * s.up) + start;
  if (others_on_pitch(s) < 2) return;
  Vec3& place = places[at(man)];
  const float from = s.up * place.x, z = s.up * place.z;
  place.x = s.up * there;
  shift_along(s, places, man, from, s.up * place.x, z);
  make_room(s, places, man, s.up * place.x, z);
}
}  // namespace

void send_full_backs(const ShapeSight& s, const RowLists& lists, TeamShape& shape, ShapePlaces& places) {
  if (s.needs_goals && (s.in_play || s.restart != Restart::corner)) return;
  if (!s.open_play() && (s.restart == Restart::corner || s.restart == Restart::free_kick)) return;   // 0x140680310, with the restarts
  if (!s.in_play && s.restart == Restart::goal_kick) return;
  const int32_t last_time = std::exchange(shape.overlapping, kNobodyInShape);
  const int32_t level = s.attack_level;
  if (lists[0].count >= 4) {
    const float ahead = 6.0f - ((ramp_down(static_cast<float>(level), 0.0f, 2.0f) * 100.0f) * 3.0f) / 100.0f;
    for (int i = 0; i < kShapeMen; ++i)
      if (s.roles[at(i)] == Role::full_back) places[at(i)].x = ahead + places[at(i)].x;
  }
  if (s.secures_result || s.restart == Restart::goal_kick || s.long_kick_out) return;

  // One of them goes: the widest of the open side; without full backs a side midfielder who stands level with the centre backs.
  const float closed = closed_side(s, last_time);
  int chosen = kNoMan;
  float widest = closed * 200.0f, centre_back = 0.0f;
  bool full_backs = false;
  const auto look_at = [&](int i) {
    const float z = places[at(i)].z;
    if (sign(z) != closed && widest * closed > z * closed) chosen = i, widest = z;
  };
  for (int i = 0; i < kShapeMen; ++i) {
    if (s.roles[at(i)] == Role::centre_back) centre_back = places[at(i)].x;
    if (s.roles[at(i)] == Role::full_back) full_backs = true, look_at(i);
  }
  const bool told = s.told(4), has_target = s.target <= 21;
  if (chosen != kNoMan && ((s.men[at(chosen)].has_style(17) && !s.told(9) && !told) || s.told(8, s.player(chosen)))) chosen = kNoMan;
  if (!full_backs)
    for (int i = 0; i < kShapeMen; ++i)
      if (s.roles[at(i)] == Role::side_midfielder && std::fabs(centre_back - places[at(i)].x) <= 10.0f) look_at(i);
  if (chosen == kNoMan) return;

  const float line = s.pitch.goal.line, goes = ramp_up(s.ball_along, line * -0.3f, line * 0.3f) * 10.0f;
  const float from_throw = s.restart == Restart::throw_in ? ramp_up(s.restart_along, s.pitch.penalty_area_x - 12.0f, s.pitch.penalty_area_x) : 1.0f;
  float with_ball = (goes * ramp_up(s.ball_side, 0.0f, s.pitch.goal.half_width)) * from_throw;
  const int32_t man = man_at_ball(s);
  float apart = man <= 21 ? ramp_up(std::fabs(s.of(man).place.z - s.men[at(chosen)].place.z), 8.0f, 12.0f) : 1.0f;
  for (int i = 0; i < kShapeMen; ++i) {
    const bool full_back = s.roles[at(i)] == Role::full_back;
    Vec3& place = places[at(i)];
    if (i == chosen) {
      float more = 0.0f;
      if (told) {
        more = level == 2 ? 5.0f : level == 3 ? 10.0f : level == 4 ? 30.0f : 0.0f;
      } else if (has_target) {
        if (level == 2 || level == 3) more = 10.0f;
        else with_ball = level == 4 ? 30.0f : 0.0f;
      } else if (s.men[at(i)].has_style(16) || s.men[at(i)].has_style(18)) {
        more = goes;
        if (s.holder_level >= 2) apart = 1.0f, more = more + goes;
      }
      place.x = ((more + with_ball) * apart) + place.x;
      if (!has_target) make_room(s, places, i, s.up * place.x, s.up * place.z);
      shape.overlapping = s.player(i);
    } else if (full_back && s.spare_back) {
      go_up_to_line(s, places, i);
    } else if (full_back) {
      float half = with_ball * 0.5f;
      if (told) half += level == 3 ? 5.0f : level == 4 ? 30.0f : 0.0f;
      if (level == 2) place.x = half + place.x;
      if (level == 3) place.x = (half + 5.0f) + place.x;
      if (level == 4) place.x = (half + 10.0f) + place.x;
    }
  }
}

void spread_build_up(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const int32_t man = man_at_ball(s);
  if (man > 21) return;
  const float x = s.up * s.of(man).place.x, ahead = x - s.up * s.own_lines().back, line = s.pitch.goal.line;
  if (!(ahead < 30.0f)) return;
  const float share = (ramp_down(x, line / -3.0f, line / 3.0f) * ramp_down(ahead, 5.0f, 30.0f)) * 80.0f;

  // The places across, from left to right; they lean away from the side of the last restart.
  const float restart = sign(s.up * s.restart_z), outer = s.pitch.half_width - 1.0f;
  float right = s.pitch.goal_area_half_width + 3.7f, left = -s.pitch.goal_area_half_width - 3.7f;
  if (restart >= 0.0f) left = left + -1.2f;
  else right = right + 1.2f;
  const float middle = (restart + restart) * -1.0f;
  const int men = shape.row(Phase::attacking, ShapeRow::defence).men;
  std::array<float, kShapeMen> across{};
  if (men == 2) across = {left, right};
  if (men == 3) across = {left, middle, right};
  if (men == 4) across = {1.0f - s.pitch.half_width, left, right, outer};
  if (men == 5) across = {1.0f - s.pitch.half_width, left, middle, right, outer};
  for (int i = 0; i < kShapeMen; ++i) {
    const Seat& seat = shape.seats[1][at(i)];
    const int32_t player = s.player(i);
    if (shape.staying_back[0] == player || shape.staying_back[1] == player || shape.sent_forward == player) continue;
    if (seat.row != 0 || shape.roles[at(i)] == Role::none) continue;
    Vec3& place = places[at(i)];
    place.z = between(place.z, across[at(seat.from_left)], share);
    if (men > 3 && (seat.from_left == 0 || seat.from_left == men - 1)) place.x = between(place.x, place.x + 5.0f, share);
  }
}

void drop_spare_man(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (!s.in_play || !s.spare_back || s.told(4)) return;
  const RowPlace& row = shape.row(Phase::attacking, ShapeRow::defence);
  int spare = kNoMan, left = kNoMan, right = kNoMan;
  const auto in_row = [&](int i) { return s.men[at(i)].on_pitch && shape.seats[1][at(i)].row == 0; };
  for (int i = 0; i < kShapeMen; ++i) {
    if (s.men[at(i)].spare) spare = i;
    if (!in_row(i)) continue;
    if (row.men != 4) return;
    if (shape.seats[1][at(i)].from_left == 1) left = i;
    if (shape.seats[1][at(i)].from_left == 2) right = i;
  }
  if (spare == kNoMan || left == kNoMan || right == kNoMan) return;
  Vec3& his = places[at(spare)];
  his.z = between(places[at(left)].z, places[at(right)].z, 50.0f);
  his.x = row.back + (s.up + s.up);
  const float limit = shape.row(Phase::attacking, ShapeRow::midfield).front - 7.0f;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!in_row(i) || shape.roles[at(i)] == Role::none) continue;
    Vec3& place = places[at(i)];
    const int seat = shape.seats[1][at(i)].from_left;
    if (seat == 0 || seat == row.men - 1) place.x = std::min(place.x, limit);
    else if (std::fabs(his.z - place.z) < 18.0f) place.z = sign(place.z - his.z) * 18.0f + his.z;
  }
}

void leave_side_to_full_backs(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (!s.told(4)) return;
  int first = kNoMan, other = kNoMan;
  for (int i = 0; i < kShapeMen; ++i)
    if (s.men[at(i)].on_pitch && shape.roles[at(i)] == Role::full_back) (shape.overlapping == s.player(i) ? first : other) = i;
  for (const int back : {first, other}) {   // 0x14067B910
    if (back == kNoMan) continue;
    const float x = s.up * places[at(back)].x, z = s.up * places[at(back)].z;
    for (int i = 0; i < kShapeMen; ++i) {
      const Role role = shape.roles[at(i)];
      if (!s.men[at(i)].on_pitch || i == back || role < Role::defensive_midfielder || role > Role::winger) continue;
      Vec3& place = places[at(i)];
      const float across = place.z * s.up;
      if (sign(z) != sign(across)) continue;
      const float near = ramp_down(std::fabs(s.up * place.x - x), 10.0f, 20.0f), beside = ramp_down(std::fabs(across - z), 8.0f, 15.0f);
      place.z = place.z - ((sign(place.z) * near) * beside) * 12.0f;
    }
  }
}

void gather_at_target(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (shape.best_target > 21) return;
  const float front = shape.row(Phase::attacking, ShapeRow::attack).front;
  const float from = between(s.own_lines().back, s.own_lines().middle, 50.0f) * s.up, to = front - 10.0f;
  const float deep = to > from ? ramp_down(s.up * s.ball.x, from, to) : 0.0f;
  const int target = shape.best_target % kShapeMen;
  places[at(target)].x = between(places[at(target)].x, front, deep * 100.0f);
  if (shape.sent_forward <= 21) {
    Vec3& his = places[at(shape.sent_forward % kShapeMen)];
    const float half = s.pitch.goal_area_half_width;
    his.x = front;
    const float aside = ramp_up(std::fabs(s.ball.z), 0.0f, half) * ramp_down(s.ball_along, 10.0f, s.pitch.penalty_area_x);
    his.z = ((((half - 2.0f) * aside) * sign(s.ball.z)) * -1.0f) * s.up;
  }
  for (int i = 0; i < kShapeMen; ++i) {
    const Role role = shape.roles[at(i)];
    if (i == target || !s.men[at(i)].on_pitch || role < Role::attacking_midfielder || role == Role::winger) continue;
    const float share = (deep * 0.1f) * 100.0f;
    places[at(i)].x = between(places[at(i)].x, places[at(target)].x, share);
    places[at(i)].z = between(places[at(i)].z, places[at(target)].z, share);
  }
}

void push_up(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (!s.in_play || !s.needs_goals) return;
  std::array<Keyed, kShapeMen> men;
  for (int i = 0; i < kShapeMen; ++i) men[at(i)] = {i, shape.roles[at(i)] >= Role::full_back ? places[at(i)].x + 10.0f : places[at(i)].x};
  game_sort(men.data(), kShapeMen, [](const Keyed& a, const Keyed& b) { return a.key < b.key; });
  for (size_t n = 0; n < 7; ++n) {
    float& x = places[at(men[n].man)].x;
    x = between(x, shape.row(Phase::attacking, ShapeRow::attack).front, 80.0f);
  }
}

void spread_last_men(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (!s.needs_goals || (!s.in_play && s.restart == Restart::corner)) return;
  std::vector<Keyed> men;
  size_t defenders = 0, staying = 0;
  for (int i = 0; i < kShapeMen; ++i) {
    const Role role = s.planned(PlanPhase::with_ball).roles[at(i)];
    if (!s.men[at(i)].on_pitch || role == Role::none) continue;
    const bool defends = role <= Role::full_back, stays = s.player(i) != shape.sent_forward;
    defenders += defends, staying += defends && stays;
    if (stays) men.push_back({i, places[at(i)].x});
  }
  if (defenders <= 1 && staying == 1) return;
  const size_t count = std::min(staying > 1 ? staying : defenders, men.size());
  if (count == 0) return;
  sort_by_key(men);
  men.resize(count);
  for (Keyed& man : men) man.key = places[at(man.man)].z;
  sort_by_key(men);
  const float half = count >= 5 ? 22.0f : count == 4 ? 18.0f : count == 3 ? 15.0f : 10.0f;
  const float step = count > 1 ? (half + half) / static_cast<float>(count - 1) : 0.0f;
  const float back = shape.row(Phase::attacking, ShapeRow::defence).front, midfield = shape.row(Phase::attacking, ShapeRow::midfield).front;
  const float aside = ramp_up(std::fabs(s.ball.z), 0.0f, s.pitch.penalty_area_half_width - 5.0f);
  for (size_t n = 0; n < count; ++n) {
    Vec3& place = places[at(men[n].man)];
    place.x = back;
    if (count > 3 && (n == 0 || n == count - 1)) {
      place.x = back + 8.0f;
      if (midfield > back + 8.0f) place.x = between(back + 8.0f, midfield, aside * 50.0f);
    }
    place.z = count > 1 ? static_cast<float>(n) * step - half : 0.0f;
  }
}

void place_attack(const ShapeSight& s, const RowLists& lists, TeamShape& shape, ShapePlaces& places) {
  choose_staying_back(s, shape);
  stretch_attack(s, shape, places);
  if (s.tuning.side_shift_steps > 0) shift_to_ball_side(s, shape, places);
  if (s.tuning.widening_steps > 0) widen_attack(s, lists, places);
  step_up_for_passer(s, places);
  pull_towards_rows(s, shape, places);
  if (s.tuning.overlap_steps > 0) send_full_backs(s, lists, shape, places);
  if (s.in_play) spread_build_up(s, shape, places);
  drop_spare_man(s, shape, places);
  leave_side_to_full_backs(s, shape, places);
  gather_at_target(s, shape, places);
  push_up(s, shape, places);
  spread_last_men(s, shape, places);
  if (!s.in_play) return;
  const float limit = std::fmax(s.up * s.ball.x, s.other_offside_line()) + -2.2f;
  for (Vec3& place : places) place.x = std::min(place.x, limit);
}

}  // namespace pes::match
