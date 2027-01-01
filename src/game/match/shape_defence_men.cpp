// What single men of a defending team do beside standing in their row: they trade places, close a gap, cover a neighbour or press at the side of the ball.
// Source: PES2021.exe 1.01.00, what 0x140681FF0 calls; each function names its own. Results are checked against the original to the last bit.
#include <cmath>
#include <utility>

#include "match/game_sort.h"
#include "match/shape_defence.h"
#include "match/shape_helpers.h"
#include "math/ramp.h"

namespace pes::match {
namespace {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kTaskStayBefore = 58;

int men_in_row(const ShapeSight& s, const DefendingRows& rows, int32_t row) {   // 0x1405CD4F0
  int n = 0;
  for (int i = 0; i < kShapeMen; ++i) n += s.men[at(i)].on_pitch && rows.now[at(i)].row == row;
  return n;
}
int man_of_seat(const ShapeSight& s, const DefendingRows& rows, int32_t row, int from_left) {
  for (int i = 0; i < kShapeMen; ++i)
    if (rows.now[at(i)].row == row && rows.now[at(i)].from_left == from_left && s.men[at(i)].on_pitch) return i;
  return kNoMan;
}

// 1 once the ball is out of the own penalty area. 0x1406881F0
float out_of_box(const ShapeSight& s, int32_t row, int defenders) {
  const bool few = row == 0 && defenders < 4;
  const float further = few ? 5.0f : 0.0f, box = s.pitch.penalty_area_x, share = ramp_up(s.ball_along, (2.0f - box) + further, (18.0f - box) + further);
  return few ? share * 0.6f : share;
}

// 0x140686190, with 0x140687310
class Gaps {
 public:
  Gaps(const ShapeSight& sight, const DefendingRows& rows, const RowLists& lists, const TeamShape& shape, ShapePlaces& places)
      : s(sight), rows(rows), shape(shape), places(places), before(places), late(without_late_defenders(sight, lists[0].count)) {
    for (size_t r = 0; r < kShapeRows; ++r)
      if (lists[r].count > 1) gap[r] = (lists[r].right - lists[r].left) / static_cast<float>(lists[r].count - 1);
    const float line = s.own_lines().back;
    near_line = ahead_of(line, s.ball.x, 7.0f, s.up) ? ramp_down(std::fabs(s.ball.x - line), 7.0f, 18.0f) : 1.0f;
  }
  void close();

 private:
  const ShapeSight& s;
  const DefendingRows& rows;
  const TeamShape& shape;
  ShapePlaces& places;
  const ShapePlaces before;
  const std::optional<LateDefenders> late;
  std::array<float, kShapeRows> gap{};                      // between two neighbours of each row
  float near_line = 1;                                      // 1: the ball is at the defensive line

  bool alone(int i) const { return late && (late->men >> i & 1) != 0; }   // one of those who form the back row without the late ones
  float strength(int32_t row) const { return row == 0 ? s.tuning.closes_gaps + near_line * s.tuning.closes_gaps_at_line : s.tuning.closes_gaps; }
  int neighbour(int i, int seat) const { return alone(i) ? (seat >= 0 && seat < kShapeMen ? late->row.men[at(seat)].man : kNoMan) : man_of_seat(s, rows, rows.now[at(i)].row, seat); }
  int seat_of(int i) const;
  float missing(int i, int other, int way) const;
  float beside(int i, int other, int way, float from, float shift, bool may_stay) const;
  void close(int i);
};

int Gaps::seat_of(int i) const {
  if (!alone(i)) return rows.now[at(i)].from_left;
  for (int n = 0; n < late->row.count; ++n)
    if (late->row.men[at(n)].man == i) return n;
  return kNoMan;
}

// How much the neighbour is missing where he belongs, 0 to 1: he is not at the right depth, or away to the other side. 0x140687310
float Gaps::missing(int i, int other, int way) const {
  const int32_t row = rows.now[at(i)].row;
  const Vec3 &his = s.men[at(other)].place, &wanted = before[at(other)];
  const float x = his.x * s.up;
  float off = std::fabs(wanted.x - x), least = 4.0f, most = 10.0f;
  if (row == 0) least = 2.0f, most = 8.5f, off = std::fmin(off, std::fabs(x - s.up * s.own_lines().back));
  if (wanted.x > x) least = 6.0f, most = 10.0f;
  off = ramp_up(off, least, most);

  const float across = his.z * s.up - wanted.z, apart = before[at(i)].z - wanted.z, reach = std::fmin(1.0f, strength(row) + 0.15f);
  const bool same_spot = s.anchor && std::fabs(apart) < 0.1f;
  float away = 0.0f;
  if ((same_spot && way < 0 && across < 0.0f) || (same_spot && way > 0 && across >= 0.0f) || (across < 0.0f ? -1.0f : 1.0f) != sign(apart))
    away = ramp_up(std::fabs(across), 0.5f, reach * gap[at(row)]);
  if (row == 0) {
    const float moved = places[at(other)].z - wanted.z;
    if (static_cast<float>(way) == sign(moved)) away = std::fmax(ramp_up(std::fabs(moved), 0.0f, reach * gap[0]), away);
  }
  if (off <= away) return std::fmax(off, away);
  return std::fmax(away, ramp_up(std::fabs(s.men[at(i)].place.x * s.up - x), 1.0f, 3.5f) * std::fmax(off, away));
}

// Where he comes to when he goes `shift` towards his neighbour: not past him, and with the ball between two men not right beside the ball.
float Gaps::beside(int i, int other, int way, float from, float shift, bool may_stay) const {
  const float was = before[at(i)].z, his = places[at(other)].z, ball = s.up * s.ball.z;
  float z = from + shift;
  const float room = std::fmin(std::fabs(from - his), 1.5f);
  if (room > 0.0f && (static_cast<float>(way) != sign(his - z) || room > std::fabs(his - z))) z = his - static_cast<float>(way) * room;
  // The original compares a place seen along the attack with the ball as it lies on the pitch.
  if (sign(z - ball) != sign(was - ball) && std::fabs(s.ball.z) > 8.0f && std::fabs(s.ball.z - z) < 3.5f && (!may_stay || std::fabs(z) > std::fabs(was) || sign(z) != sign(was)))
    z = sign(z - s.ball.z) * 3.5f + ball;
  if (s.anchor && std::fabs(shift) > 0.0f) {
    const float apart = was - before[at(other)].z, least = std::fabs(apart) * strength(rows.now[at(i)].row);
    if (sign(z - his) == sign(shift) || least > std::fabs(z - his)) z = sign(apart) * least + his;
  }
  return z;
}

void Gaps::close(int i) {
  const int32_t row = rows.now[at(i)].row;
  if (row < 0 || row >= kShapeRows || (late && row == 0 && !alone(i))) return;
  const int count = late && row == 0 ? late->row.count : men_in_row(s, rows, row);
  if (count <= 1) return;
  const float was = before[at(i)].z;
  const int to_ball = s.up * was <= s.ball.z ? 1 : -1, way = static_cast<int>(s.up) * to_ball, found = seat_of(i), seat = found == kNoMan ? 0 : found;
  if (seat == (way > 0 ? count - 1 : 0)) return;
  float weight = 1.0f;
  if (outermost_of_row(s, shape, i, true)) {
    weight = ramp_down(std::fabs(s.ball_across), 10.0f, s.pitch.penalty_area_half_width);
    if (weight <= 0.0f) return;
  }
  const int towards = neighbour(i, seat + way);
  if (towards >= kNoMan) return;
  float& z = places[at(i)].z;
  const float full = strength(row) * gap[at(row)], share = missing(i, towards, way);
  if (share > 0.0f) z = beside(i, towards, way, z, (((full * share) * weight) * static_cast<float>(to_ball)) * s.up, true);

  // The neighbour on the other side.
  if (count < 3 || seat == 0 || seat == count - 1) return;
  const int back = way > 0 ? -1 : 1;
  if (std::fabs(was) > 10.0f && sign(was) == static_cast<float>(back)) return;
  const int other = neighbour(i, seat + back);
  if (other >= kNoMan) return;
  const int his_seat = seat_of(other);
  if (his_seat == kNoMan || his_seat == 0 || his_seat == count - 1) return;
  const float his_share = missing(i, other, back);
  if (his_share <= 0.0f) return;
  const float there = beside(i, other, back, was, ((full * his_share) * weight) * static_cast<float>(back), false);
  z = between(z, there, std::fmax(ramp_down(share, 0.0f, 1.0f), ramp_up(his_share, 0.0f, 1.0f)) * 100.0f);
}

// Those on the left of the ball first, then the others, each time from the ball on.
void Gaps::close() {
  const float ball = s.up * s.ball.z;
  std::array<std::vector<Keyed>, 2> sides;
  for (int i = 0; i < kShapeMen; ++i) sides[before[at(i)].z <= ball ? 0 : 1].push_back({i, std::fabs(before[at(i)].z - ball)});
  for (std::vector<Keyed>& side : sides) {
    sort_by_key(side);
    for (const Keyed& man : side) close(man.man);
  }
}
}  // namespace

void trade_places(const ShapeSight& s, const RowLists& lists, ShapePlaces& places) {
  for (size_t r = 0; r < 2; ++r) {
    const RowList& list = lists[r];
    if (list.count < 2) continue;
    for (int n = 0; n < list.count; ++n) {
      const int i = list.men[at(n)].man;
      if (i >= kShapeMen) continue;
      const ShapeMan& man = s.men[at(i)];
      if (!man.on_pitch || man.task != kTaskStayBefore || static_cast<uint32_t>(man.task_frames) <= static_cast<uint32_t>(2 * static_cast<int32_t>(s.rate))) continue;
      for (const int k : {n - 1, n + 1}) {
        const int j = k >= 0 && k < list.count ? list.men[at(k)].man : kNoMan;
        if (j >= kShapeMen || !s.men[at(j)].on_pitch) continue;
        const ShapeMan& other = s.men[at(j)];
        if (std::fabs(other.place.z - man.place.z) > 3.5f) continue;
        const float his = places[at(j)].z, beyond = man.place.z * s.up - his;
        const bool nearer = std::fabs(his - places[at(i)].z) * s.tuning.trades_from > std::fabs(beyond) || (k == 0 && beyond < 0.0f) || (k == list.count - 1 && beyond > 0.0f);
        const bool runs_away = sign(other.runs_to.z - man.place.z) != sign(other.place.z - man.place.z) && std::fabs(other.place.z - other.runs_to.z) > 3.5f;
        if (!nearer || runs_away) continue;
        std::swap(places[at(i)], places[at(j)]);
        break;
      }
    }
  }
}

void close_gaps(const ShapeSight& s, const DefendingRows& rows, const RowLists& lists, const TeamShape& shape, ShapePlaces& places) { Gaps(s, rows, lists, shape, places).close(); }

void stagger_midfield(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const float ball = s.up * s.ball.x;
  if (shape.rows[0][0].men < 3 || shape.rows[0][1].back + 2.0f > ball || static_cast<uint32_t>(s.ball_zone) > 2) return;   // 0x140688280
  const TeamLines& own = s.own_lines();
  if (!(between(own.middle, own.middle, 10.0f) * s.up <= ball)) return;
  const float aside = ramp_up(std::fabs(s.ball.z), 15.0f, s.pitch.half_width - 3.0f), side = sign(s.up * s.ball.z);
  if (aside <= 0.0f) return;
  // Both rows from the side of the ball on.
  int keeper = kNoMan;
  for (int i = kShapeMen - 1; i >= 0; --i)
    if (s.men[at(i)].on_pitch && s.before->roles[at(i)] == Role::none) keeper = i;   // 0x140A62610
  std::array<std::vector<Keyed>, 2> rows;
  for (int i = 0; i < kShapeMen; ++i) {
    const Seat& seat = shape.seats[0][at(i)];
    if (seat.row == 1 || (seat.row == 0 && i != keeper)) rows[at(seat.row)].push_back({i, static_cast<float>(static_cast<uint8_t>(seat.from_left))});
  }
  for (std::vector<Keyed>& row : rows) {
    if (side <= 0.0f) sort_by_key(row);
    else game_sort(row.data(), static_cast<int32_t>(row.size()), [](const Keyed& a, const Keyed& b) { return a.key < b.key; });
  }
  const auto& [defence, midfield] = rows;
  for (size_t n = 1; n < midfield.size() && n < defence.size(); ++n) {
    float& z = places[at(midfield[n].man)].z;
    const float was = z, in_front = places[at(midfield[n - 1].man)].z, first = places[at(defence[n - 1].man)].z;
    const float middle = first - (std::fabs(first - places[at(defence[n].man)].z) * 0.5f) * side;
    if (std::fabs(middle) > std::fabs(was) && sign(middle - was) != sign(s.up * s.ball.z - was)) continue;
    const float percent = 100.0f - static_cast<float>(n - 1) * 30.0f, apart = std::fabs(in_front - was);
    if (percent < 0.0f || !(apart >= 7.0f)) continue;
    const float most = (apart * 0.4f) * aside, there = between(was, middle, percent);
    z = std::fabs(was - there) <= most ? there : sign(there - was) * most + was;
    if (std::fabs(z - in_front) < 7.0f) z = in_front - sign(in_front - z) * 7.0f;
  }
}

void cover_neighbours(const ShapeSight& s, const DefendingRows& rows, int defenders, ShapePlaces& places) {
  const ShapeTuning& t = s.tuning;
  const float ball = s.ball.z * s.up;
  std::array<float, kShapeRows> least;
  least.fill(10000.0f);
  std::array<int, kShapeRows> nearest;
  nearest.fill(kNoMan);
  const auto plays = [&](int i) { return s.men[at(i)].on_pitch && s.before->roles[at(i)] != Role::none; };
  for (int i = 0; i < kShapeMen; ++i) {
    const int32_t row = rows.now[at(i)].row;
    if (!plays(i) || row >= kShapeRows) continue;
    if (const float far = std::fabs(ball - places[at(i)].z); least[at(row)] > far) least[at(row)] = far, nearest[at(row)] = i;
  }
  for (int i = 0; i < kShapeMen; ++i) {
    const int32_t row = rows.now[at(i)].row, seat = rows.now[at(i)].from_left;
    if (!plays(i) || row >= 2 || nearest[at(row)] == i) continue;
    const int count = men_in_row(s, rows, row);
    if (count < 2 || seat == (ball < 0.0f ? 0 : count - 1)) continue;
    float& z = places[at(i)].z;
    const float way = sign(ball - z);
    if (seat == (way > 0.0f ? count - 1 : 0)) continue;
    const int other = man_of_seat(s, rows, row, seat + static_cast<int>(way));
    if (other == kNoMan) continue;
    const float his = s.men[at(other)].place.z * s.up;
    if (sign(his - z) != way || sign(ball - his) != way) continue;
    const float apart = std::fabs(z - his);
    float reach = (row == 0 ? t.covers_in_defence : t.covers_in_midfield) + ramp_up(std::fabs(z - ball), 28.0f, 45.0f) * 5.0f;
    reach = reach + (1.0f - out_of_box(s, row, defenders)) * 5.0f;
    if (t.covers_in_midfield > apart) {
      if (apart >= 8.0f) continue;
      reach = 8.0f;
    }
    const float there = his - math::table_sine(ramp_up(apart, 0.0f, reach) * 90.0f, 1.0f) * (reach * way);
    if (std::fabs(there - his) > std::fabs(z - his)) continue;
    z = std::fabs(z - there) >= 6.0f ? sign(there - z) * 6.0f + z : there;
  }
}

void hold_outer_midfielders(const ShapeSight& s, const RowLists& lists, const TeamShape& shape, ShapePlaces& places) {
  if (s.told(16) || lists[0].count > 3 || lists[1].count < 4) return;
  const float ball = s.up * s.ball.x, most = std::fmax(between(shape.rows[0][0].back, shape.rows[0][1].back, 50.0f), ball);
  for (int i = 0; i < kShapeMen; ++i) {
    const Seat& seat = shape.seats[0][at(i)];
    if (seat.row != 1 || (seat.from_left != 0 && seat.from_left != lists[1].count - 1)) continue;
    if (ball <= s.up * s.men[at(i)].place.x && places[at(i)].x > most) places[at(i)].x = most;
  }
}

void place_wide_men(const ShapeSight& s, const DefendingRows& rows, const TeamShape& shape, ShapePlaces& places) {
  if (!s.told(16)) return;
  const auto& [defence, midfield, attack] = shape.rows[0];
  const float side = sign(s.ball_across) * s.up;
  for (int i = 0; i < kShapeMen; ++i) {
    const auto duty = std::find_if(rows.wide.begin(), rows.wide.end(), [&](const WideDuty& d) { return d.man == i; });
    if (!s.men[at(i)].on_pitch || duty == rows.wide.end() || !may_come_inside(s, i)) continue;
    Vec3& place = places[at(i)];
    place.x = duty->back ? between(midfield.back, defence.back, duty->share * 100.0f) : between(attack.front, midfield.back, duty->share * 100.0f);
    if (shape.seats[0][at(i)].row != 1 || sign(place.z) == side) continue;
    for (int j = 0; j < kShapeMen; ++j) {
      const Seat& seat = shape.seats[0][at(j)];
      if (j == i || !s.men[at(j)].on_pitch || s.roles[at(j)] == Role::none || seat.row != 0 || seat.from_left != (side > 0.0f ? 0 : defence.men - 1)) continue;
      // Not further inside than the outermost defender there.
      float z = places[at(j)].z - side * 6.0f;
      const float least = s.pitch.middle + 5.0f, most = s.pitch.penalty_area_half_width;
      if (least > std::fabs(z)) z = least * sign(z);
      if (std::fabs(z) > most) z = sign(z) * most;
      if (side > 0.0f ? z < place.z : z > place.z) place.z = z;
      break;
    }
  }
}

void draw_midfield_to_ball(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (!s.midfield_to_ball || !s.in_play || s.in_hands) return;
  const float ball = s.up * s.ball.z;
  for (int i = 0; i < kShapeMen; ++i) {
    float& z = places[at(i)].z;
    if (s.men[at(i)].on_pitch && shape.roles[at(i)] != Role::none && shape.seats[0][at(i)].row == 1 && std::fabs(z - ball) <= 18.0f) z = between(z, ball, 50.0f);
  }
}

void press_at_side(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  if (s.instructions[5] != 1 || s.secures_result) return;
  const float aside = ramp_up(std::fabs(s.ball.z), s.pitch.penalty_area_half_width - 3.0f, s.pitch.half_width - 7.0f), ball = s.up * s.ball.x;
  const float up_to = between(shape.rows[0][1].back, shape.rows[0][2].back, 40.0f);
  for (int i = 0; i < kShapeMen; ++i) {
    if (!outermost_of_row(s, shape, i, true) || shape.seats[0][at(i)].row != 1) continue;
    float& x = places[at(i)].x;
    if (x <= ball) x = std::min(between(x, up_to, aside * 90.0f), ball);
    return;
  }
}

void line_up_outermost(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const int defenders = shape.rows[0][0].men, midfielders = shape.rows[0][1].men;
  if (defenders > midfielders) return;
  const float side = sign(s.ball_across) * s.up;
  std::array<int, 2> outermost{kNoMan, kNoMan};             // on the side away from the ball, of both rows
  for (int i = 0; i < kShapeMen; ++i) {
    const Seat& seat = shape.seats[0][at(i)];
    if (!s.men[at(i)].on_pitch || s.roles[at(i)] == Role::none || seat.row == 2) continue;
    if (seat.from_left == (side <= 0.0f ? (seat.row == 1 ? midfielders : defenders) - 1 : 0)) outermost[seat.row == 1 ? 1 : 0] = i;
  }
  if (outermost[0] == kNoMan || outermost[1] == kNoMan) return;
  float& z = places[at(outermost[1])].z;
  const float his = places[at(outermost[0])].z;
  if (side <= 0.0f ? his <= z : z <= his) return;
  z = (((ramp_down(std::fabs(his - z), 3.0f, 8.0f) * 0.35f + 0.65f) * 100.0f) * (his - z)) / 100.0f + z;
}

void send_named_forwards(const ShapeSight& s, const TeamShape& shape, ShapePlaces& places) {
  const float aside = ramp_up(s.ball_side, 8.0f, s.pitch.half_width - 7.0f), side = sign(s.up * s.ball_across);
  for (int i = 0; i < kShapeMen; ++i) {
    if (!s.men[at(i)].on_pitch || !s.told(15, s.player(i)) || shape.seats[0][at(i)].row != 2) continue;
    Vec3& place = places[at(i)];
    place.z = (side * 12.0f) * aside + shape.formation[0][at(i)].z;
    if (const float end = s.pitch.goal.line + -2.0f; std::fabs(place.x) > end) place.x = sign(place.x) * end;   // 0x140A544D0
    if (std::fabs(place.z) > s.pitch.half_width) place.z = sign(place.z) * s.pitch.half_width;
  }
}

RowLists place_defence(ShapeSight& s, DefendingRows& rows, TeamShape& shape, ShapePlaces& places) {
  constexpr std::array<Role, 4> kRoles{Role::centre_back, Role::centre_midfielder, Role::second_striker, Role::none};
  keep_duties(s, shape, rows);
  for (int i = 0; i < kShapeMen; ++i) {
    s.roles[at(i)] = kRoles[at(rows.now[at(i)].row)];
    if (const int32_t home = rows.home[at(i)].row; home < kShapeRows) shape.home_rows[at(i)] = home;
  }
  RowLists lists = lists_by_duty(s, rows, shape);
  const int defenders = lists[0].count;
  for (const ShapeRow row : {ShapeRow::defence, ShapeRow::midfield, ShapeRow::attack}) set_row_width(s, row, defenders, lists[static_cast<size_t>(row)]);
  if (s.up * s.ball_across > 0.0f)
    for (RowList& list : lists) mirror(list);
  place_men_in_rows(s, lists, shape, places);
  if (s.part != 2) trade_places(s, lists, places);
  if (shape.screening <= 21) {
    float& x = places[at(shape.screening % kShapeMen)].x;
    x = std::min(x, between(shape.rows[0][1].front, shape.rows[0][0].front, 70.0f));
  }
  close_gaps(s, rows, lists, shape, places);
  if (s.tuning.staggers_midfield) stagger_midfield(s, shape, places);
  cover_neighbours(s, rows, defenders, places);
  hold_outer_midfielders(s, lists, shape, places);
  place_wide_men(s, rows, shape, places);
  draw_midfield_to_ball(s, shape, places);
  press_at_side(s, shape, places);
  line_up_outermost(s, shape, places);
  send_named_forwards(s, shape, places);
  return lists;
}

}  // namespace pes::match
