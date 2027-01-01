// The shape of a team that has the ball: the block is stretched and turned to the ball, and single men leave their row.
// Source: PES2021.exe 1.01.00, 0x14067B640 and what it calls; each function names its own. Results are checked against the original to the last bit.
#include <algorithm>
#include <cmath>

#include "match/shape_helpers.h"
#include "match/team_shape.h"
#include "math/ramp.h"

namespace pes::match {
namespace {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

float at_most(float share, float limit) { return share <= limit ? std::fmax(0.0f, share) : limit; }

// Where the ball is between two of the team's own rows, each limit 30 % of the way towards the row in front of it.
float past_middle(const ShapeSight& s) {
  const TeamLines& own = s.own_lines();
  return ramp_up(s.ball_along, between(own.back, own.middle, 30.0f) * s.up, between(own.middle, own.front, 30.0f) * s.up);
}

// Who stands within ten metres ahead or behind of a place and on the same side makes room: up to eight metres to the side. 0x14067B250
void make_room(const ShapeSight& s, ShapePlaces& places, int man, float x, float z) {
  for (int k = 0; k < kShapeMen; ++k) {
    Vec3& other = places[at(k)];
    if (!s.men[at(k)].on_pitch || k == man) continue;
    const float across = s.up * other.z;
    if (sign(z) != sign(across)) continue;
    const float near = ramp_down(std::fabs(s.up * other.x - x), 5.0f, 10.0f), gap = z - across;
    if (near * 8.0f > std::fabs(gap)) other.z = (across - (sign(gap) * 8.0f) * near) * s.up;
    if (std::fabs(other.z) > s.pitch.half_width) other.z = s.pitch.half_width * sign(other.z);
  }
}
}  // namespace

ShapeRow row_of(Role role) {
  if (role >= Role::defensive_midfielder && role <= Role::attacking_midfielder) return ShapeRow::midfield;
  return role >= Role::second_striker && role <= Role::centre_forward ? ShapeRow::attack : ShapeRow::defence;
}

bool ShapeSight::told(int kind, int32_t whom) const {
  return std::any_of(advanced.begin(), advanced.end(), [&](const AdvancedInstruction& a) { return a.kind == kind && a.player == whom; });
}

bool may_come_inside(const ShapeSight& s, int man) {
  if (!s.told(16) || s.told(15, s.player(man))) return false;
  const TeamShape& b = *s.before;
  const Role role = b.roles[at(man)];
  if ((role != Role::side_midfielder && role != Role::winger) || !s.men[at(man)].on_pitch) return false;
  if (std::count_if(b.roles.begin(), b.roles.end(), [](Role r) { return r == Role::centre_back || r == Role::full_back; }) > 4) return false;
  if (role == Role::side_midfielder) return true;
  for (int k = 0; k < kShapeMen; ++k)   // a winger only without a side midfielder on his side
    if (s.men[at(k)].on_pitch && k != man && b.roles[at(k)] == Role::side_midfielder && sign(b.formation[0][at(man)].z) == sign(b.formation[0][at(k)].z)) return false;
  return true;
}

bool outermost_of_row(const ShapeSight& s, const TeamShape& shape, int man, bool near_ball) {
  if (!s.men[at(man)].on_pitch) return false;
  const Seat& seat = shape.seats[at(s.has_ball)][at(man)];
  const bool first = seat.from_left == 0, last = seat.from_left == shape.rows[at(s.has_ball)][at(seat.row)].men - 1;
  if (!near_ball) return last || first;
  const bool right = s.up * s.ball.z > 0.0f;
  if (!s.has_ball) return right ? last : first;
  // With the ball the order is the formation's, of all men of the row.
  int outermost = kNoMan;
  for (int k = 0; k < kShapeMen; ++k) {
    if (shape.roles[at(k)] == Role::none || shape.seats[1][at(k)].row != seat.row) continue;
    const float z = shape.formation[0][at(k)].z;
    if (outermost == kNoMan || (right ? z >= shape.formation[0][at(outermost)].z : z < shape.formation[0][at(outermost)].z)) outermost = k;
  }
  return outermost == man;
}

void choose_staying_back(const ShapeSight& s, TeamShape& shape) {
  const std::array<int32_t, 2> before = shape.staying_back;
  shape.staying_back = {kNobodyInShape, kNobodyInShape};
  const bool free_kick = !s.in_play && s.restart == Restart::free_kick && !s.penalty_follows, told = s.told(4);
  const int32_t ball_man = s.last_touch <= 21 ? s.last_touch : s.nearest_to_ball;
  std::array<int32_t, 2> best{kNobodyInShape, kNobodyInShape};
  std::array<float, 2> least{100000.0f, 100000.0f};
  for (int i = 0; i < kShapeMen; ++i) {
    const ShapeMan& man = s.men[at(i)];
    const int32_t p = s.player(i);
    if (!man.on_pitch || p == shape.sent_forward) continue;
    const bool holds = man.defends_as == Role::defensive_midfielder || man.defends_as == Role::centre_midfielder;
    if (!holds && !((told || s.target_man) && man.defends_as == Role::attacking_midfielder)) continue;
    if (man.task > 1 && man.task != 34) continue;
    float cost = s.up * (man.kept_by_referee || p == ball_man ? man.place.x : shape.formation[0][at(i)].x);
    if (!free_kick && p != ball_man) cost = between(cost, cost + 30.0f, ramp_down(level(man.place, s.ball), 10.0f, 30.0f) * 100.0f);
    if (p == before[0]) cost -= 3.0f;
    if (p == before[1]) cost -= 3.0f;
    if (man.defends_as == Role::defensive_midfielder) cost -= 5.0f;
    else if (man.defends_as == Role::attacking_midfielder) cost += 15.0f;
    if (man.has_style(11)) cost -= 30.0f;
    if (man.has_style(8)) cost += 30.0f;
    if (man.has_style(9)) cost += 30.0f;
    if (man.spare) cost -= 10.0f;
    if (least[0] > cost) {
      if (best[0] != kNobodyInShape) least[1] = least[0], best[1] = best[0];
      least[0] = cost, best[0] = p;
    } else if (least[1] > cost) {
      least[1] = cost, best[1] = p;
    }
  }
  if (best[0] == kNobodyInShape) return;
  shape.staying_back[0] = best[0];
  if (s.in_play && (told || s.target_man || s.attack_level < 2)) shape.staying_back[1] = best[1];
}

void stretch_attack(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const float half_width = s.pitch.half_width, box = s.pitch.penalty_area_x, box_side = s.pitch.penalty_area_half_width;
  const float across = s.in_hands ? s.real_ball.z : s.ball_across, aside = s.in_hands ? std::fabs(across) : s.ball_side;
  const Extent& all = s.extents[kShapeRows];
  const RowPlace& attack = shape.row(s.phase, ShapeRow::attack);
  const float length = all.front - all.back, width = all.right - all.left;
  const float stretch = length > 0.0f ? (attack.front - shape.row(s.phase, ShapeRow::defence).back) / length : 0.0f;
  const bool through_middle = s.instructions[2] != 0, open = s.open_play();

  float wanted = width;
  if (width >= 25.0f) wanted = (through_middle ? 42.0f : 45.0f) - math::table_sine(ramp_down(width, 25.0f, 35.0f) * 90.0f, 1.0f) * 15.0f;
  if (!open && s.restart == Restart::throw_in) wanted = s.tuning.width_throw_in;
  else if (!open && s.restart == Restart::goal_kick) wanted = s.restart_kind == 1 ? s.tuning.width_long_goal_kick : s.tuning.width_short_goal_kick;
  const float widening = width > 0.0f ? wanted / width : 1.0f;

  // The whole block goes to the side of the ball.
  const float left = all.left - (wanted - width) * 0.5f;
  float margin = s.tuning.side_margin + (through_middle ? 10.0f : 5.0f);
  if (!open) margin = s.restart == Restart::throw_in || s.restart == Restart::goal_kick ? 3.0f : 8.0f;
  const float left_at_ball = s.up * across <= 0.0f ? margin - half_width : (half_width - margin) - wanted;
  const float middle = (wanted * 0.5f) + between(left, left_at_ball, ramp_up(aside, 0.0f, box_side) * 100.0f);

  // How far single men give up their side and come to the middle.
  const float in_front = s.ball_along > 0.0f && !s.in_hands ? ramp_up(s.ball_along, 5.0f, box - 15.0f) : 0.0f;
  float through = 0.0f;
  if (open && through_middle && !s.in_hands) {
    const TeamLines& own = s.own_lines();
    through = ramp_up(s.ball_along, between(own.middle, own.front, 30.0f) * s.up, between(own.front, own.middle, 0.0f) * s.up) * 0.9f;
  }
  const float ball_inside = ramp_down(aside, 4.0f, box_side - 2.0f), far_from_goal = ramp_down(s.ball_along, 7.0f, box - 13.0f);
  const bool stays_wide = s.told(1);
  for (int i = 0; i < kShapeMen; ++i) {
    const Role role = s.roles[at(i)];
    const ShapeMan& man = s.men[at(i)];
    Vec3& place = places[at(i)];
    if (role == Role::none) continue;
    float share = man.has_style(6) ? past_middle(s) : through;
    const bool forward = role == Role::second_striker || role == Role::centre_forward;
    const bool outside = is_wide(role) || (!forward && outermost_of_row(s, shape, i, true));
    if (outside) share *= ball_inside;
    share = std::fmax(in_front, share);
    if (s.needs_goals && share < 0.9f && role >= Role::side_midfielder && !outside && (!stays_wide || !outermost_of_row(s, shape, i, false))) share = 0.9f;
    if (may_come_inside(s, i)) share = at_most(share, 0.3f);
    if (man.has_style(7)) share = at_most(share, 0.1f);
    if (outside && !man.has_style(5) && !man.has_style(6)) share = at_most(share, 0.5f);
    if ((open || s.restart != Restart::free_kick) && role >= Role::defensive_midfielder) place.z = between(place.z, 0.0f, share * s.tuning.pull_to_middle);

    const float end = s.pitch.goal.line - 1.0f;
    place.x = attack.front - (all.front - place.x) * stretch;
    if (std::fabs(place.x) > end) place.x = end * sign(place.x);
    if (s.in_play) place.x = std::min(place.x, s.other_offside_line() - 2.0f);

    float follows = 1.0f;   // the block to the side
    if (forward) follows = man.has_style(2) ? at_most(std::fmin(0.6f, far_from_goal), 0.3f) : std::fmin(0.6f, far_from_goal);
    if (s.told(10, s.player(i))) follows = at_most(follows, 0.3f);
    place.z = follows * middle + widening * place.z;
    if (std::fabs(place.z) > half_width - 1.0f) place.z = sign(place.z) * (half_width - 1.0f);
  }
  if (!open) return;

  // Centre backs stay in their own half, and the block keeps a length of its own.
  float front = -s.pitch.goal.line, back = s.pitch.goal.line;
  const auto stays = [&](int i) {
    if (s.roles[at(i)] == Role::centre_back && shape.sent_forward != s.player(i) && places[at(i)].x > 0.0f) places[at(i)].x = 0.0f;
  };
  for (int i = 0; i < kShapeMen; ++i) {
    if (s.roles[at(i)] == Role::none) continue;
    back = std::fmin(places[at(i)].x, back), front = std::fmax(places[at(i)].x, front);
    stays(i);
  }
  const float least = s.tuning.block_length * 0.8f, now = std::fabs(front - back);
  if (!(least > now) || now == 0.0f) return;
  for (int i = 0; i < kShapeMen; ++i) {
    if (s.roles[at(i)] == Role::none) continue;
    places[at(i)].x = front - (front - places[at(i)].x) * (least / now);
    stays(i);
  }
}

void shift_to_ball_side(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const float box = s.pitch.penalty_area_x, near_goal = ramp_up(s.ball_along, box - 2.0f, box + 3.0f);
  float share = ramp_up(s.up * s.ball.x, box - 8.0f, box + 3.0f);
  if (s.in_play) share = std::fmax(past_middle(s) * 0.7f, share);
  share = ramp_up(std::fabs(s.ball.z), 5.0f, s.pitch.penalty_area_half_width) * share;
  if (s.told(1)) share = near_goal;
  if (share <= 0.0f) return;
  const float ball_side = sign(s.up * s.ball.z);
  for (int i = 0; i < kShapeMen; ++i) {
    float& z = places[at(i)].z;
    if (shape.roles[at(i)] < Role::full_back || sign(z) == ball_side || std::fabs(z) < 5.0f) continue;
    const float his = may_come_inside(s, i) || s.men[at(i)].has_style(7) ? near_goal : share;
    z -= ((ball_side * 5.0f + z) * (his * s.tuning.side_shift)) / 100.0f;
  }
}

void widen_attack(const ShapeSight& s, const RowLists& lists, ShapePlaces& places) {
  const bool told = s.told(1);
  if (!s.open_play() && s.restart != Restart::throw_in && !(s.restart == Restart::goal_kick && told && s.restart_kind == 1)) return;
  if ((!told && s.needs_goals) || !s.tuning.widens) return;
  const auto counts = [&](int man) { return man != kNoMan && s.men[at(man)].on_pitch && s.roles[at(man)] != Role::none; };
  std::array<int, kShapeRows> in_row{};
  for (int i = 0; i < kShapeMen; ++i)
    if (counts(i)) ++in_row[at(static_cast<int32_t>(row_of(s.roles[at(i)])))];

  // The outermost man on the side of the ball and the one on the other side. +1 looks for him on the side where z is negative.
  const int ball_way = s.up * s.ball_across < 0.0f ? 1 : -1;
  int near = kNoMan, far = kNoMan;
  size_t from_row = kShapeRows;
  for (const int way : {1, -1}) {
    const float w = static_cast<float>(way);
    int found = kNoMan;
    float z = w * -200.0f;
    for (size_t r = 0; r < kShapeRows; ++r) {
      const int count = in_row[r];
      if (count <= 1) continue;
      for (int n = 0; n < count; ++n) {
        const int man = lists[r].men[at(way == 1 ? n : count - n - 1)].man;
        if (!counts(man)) continue;
        const Role role = s.roles[at(man)];
        const float his = places[at(man)].z;
        if (way == ball_way && !told) {
          if (found == kNoMan || w * z > w * his) from_row = r, found = man, z = his;
          break;
        }
        if (is_wide(role) ? sign(w * z) != sign(w * his) : (role < Role::defensive_midfielder || role > Role::second_striker || w * his > w * z + 10.0f)) continue;
        from_row = r, found = man, z = his;
        break;
      }
    }
    (way == ball_way ? near : far) = found;
  }
  if (near == kNoMan) return;

  // Nothing to widen in a row whose men stand on one line.
  const RowList& list = lists[from_row];
  int first = 0, last = in_row[from_row] - 1;
  while (first < in_row[from_row] && !counts(list.men[at(first)].man)) ++first;
  while (last > first && !counts(list.men[at(last)].man)) --last;
  if (last <= first || !(std::fabs(places[list.men[at(first)].man].z - places[list.men[at(last)].man].z) > 0.0f)) return;

  const float box = s.pitch.penalty_area_x, side = static_cast<float>(ball_way);
  const Vec3 was = places[at(near)];
  const ShapeMan& man = s.men[at(near)];
  const float ahead = was.x - s.ball_along;
  float beside = ahead <= 15.0f ? ramp_up(ahead, -30.0f, -15.0f) : ramp_down(ahead, 15.0f, 30.0f);
  if (told) beside = ramp_down(s.ball_along, box - 2.0f, box + 3.0f);
  const float to_line = std::fabs(1.0f - s.pitch.half_width) * -1.0f;
  float wanted = between(-s.pitch.penalty_area_half_width, to_line, beside * 100.0f) * side;
  const float moves = std::fabs(was.z) >= std::fabs(wanted) ? 0.0f : 1.0f;
  if (std::fabs(was.z - wanted) > 20.0f) wanted = was.z + (ball_way == 1 ? -20.0f : 20.0f);
  const float outside = between(was.z, wanted, moves * 100.0f);
  float keeps = man.has_style(5) || man.has_style(7) || told ? 1.0f - beside : ramp_up(was.x, (s.pitch.goal.line * 0.5f - 8.0f) - s.tuning.widening_from, box);
  if (std::fabs(was.z) >= std::fabs(outside)) keeps = 0.0f;
  const float reach = std::fmin(s.pitch.half_width - 2.0f, std::fabs(between(outside, was.z, keeps * 100.0f))), inside = std::fabs(reach - 2.0f);
  float& z = places[at(near)].z;
  z = ball_way == 1 ? reach * -1.0f : reach;
  const float factor = z / was.z, crowded = s.pitch.half_width - 5.0f;
  if (std::fabs(s.up * z) > crowded) make_room(s, places, near, s.up * was.x, s.up * z);

  if (z != 0.0f) {   // the others spread in proportion
    for (int k = 0; k < kShapeMen; ++k) {
      float& other = places[at(k)].z;
      if (s.roles[at(k)] == Role::none || k == near) continue;
      if (side * other <= 2.0f) {
        other = factor * other;
      } else if (told && far != kNoMan) {
        other *= factor;
        if (std::fabs(other) > std::fabs(inside) - 5.0f) other = sign(other) * (std::fabs(inside) - 5.0f);
      }
    }
  }
  if (far == kNoMan || !(s.instructions[2] == 0 || told || may_come_inside(s, far) || s.men[at(far)].has_style(7))) return;
  Vec3& place = places[at(far)];
  const float now = side * place.z;
  float aside = std::fmin(s.pitch.half_width - 2.0f, between(now * 1.5f, now, ramp_up(s.ball_along, 10.0f, s.pitch.goal.line / 3.0f) * 100.0f));
  if (told) {
    const float front = s.up * s.own_lines().front, goes = ramp_down(s.ball_along, front - 10.0f, front - 15.0f);
    place.x = goes * 5.0f + place.x;
    aside = aside + ((inside - aside) * (goes * 100.0f)) / 100.0f;
  }
  place.z = side * aside;
  if (std::fabs(s.up * place.z) > crowded) make_room(s, places, far, s.up * place.x, s.up * place.z);
}

void step_up_for_passer(const ShapeSight& s, ShapePlaces& places) {
  const int32_t passer = s.last_touch <= 21 ? s.last_touch : s.receiver;
  if (passer > 21 || !s.of(passer).has_style(8)) return;
  for (int i = 0; i < kShapeMen; ++i)
    if (s.before->roles[at(i)] >= Role::side_midfielder) places[at(i)].x = std::min(places[at(i)].x + 5.0f, s.other_offside_line());
}

void pull_towards_rows(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const RowPlace& defence = shape.row(Phase::attacking, ShapeRow::defence);
  for (int i = 0; i < kShapeMen; ++i) {
    float& x = places[at(i)].x;
    if (s.men[at(i)].has_style(11)) x = between(x, defence.front, 20.0f);
    if (s.in_play && s.men[at(i)].has_style(17)) x = between(x, defence.back, 50.0f);
  }
}

}  // namespace pes::match
