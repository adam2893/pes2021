// Which row each man of a defending team belongs to. At home he is in the row of his role; when a defender has been drawn out, a midfielder falls back for him, and when
// two men have changed places, they change their duties too. The team keeps this from frame to frame, so that nobody changes to and fro.
// Source: PES2021.exe 1.01.00, 0x1405CE4F0 and what it calls; each function names its own. Results are checked against the original to the last bit.
#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

#include "match/shape_duties.h"
#include "math/ramp.h"
#include "math/angle.h"

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kBack = 0, kMiddle = 1, kFront = 2, kNoRow = 3;
constexpr int32_t kTaskFollow = 54, kTaskStayBefore = 58, kTaskFree = 61, kTaskNext50 = 50;
constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
int32_t row_number(Role role) { return role == Role::none ? kNoRow : static_cast<int32_t>(row_of(role)); }

// Up the pitch of somebody by more than `metres`. 0x140A4C720, 0x140A4C6E0
bool ahead_of(float x, float other, float metres, float up) { return up * other > (up * metres + x) * up; }

struct Keyed {
  int man;
  float key;
};
void sort_by_key(std::vector<Keyed>& men) {   // 0x140A79640
  std::stable_sort(men.begin(), men.end(), [](const Keyed& a, const Keyed& b) { return a.key < b.key; });
}

class Duties {
 public:
  Duties(const ShapeSight& sight, const TeamShape& shape, DefendingRows& rows) : s(sight), shape(shape), d(rows) {}

  void rows_at_home();
  void drop_men_who_left();
  void screening_men();
  void pick_defenders();
  void pick_midfielders();
  void back_to_the_rest();
  void defenders_come_home();
  void seats(bool settle);
  void seats_without_guests();
  void exchange();
  void exchange_in_row();

 private:
  const ShapeSight& s;
  const TeamShape& shape;
  DefendingRows& d;

  const ShapeMan& man(int i) const { return s.men[at(i)]; }
  const ShapeTuning& tune() const { return s.tuning; }
  bool plays(int i) const { return man(i).on_pitch && shape.roles[at(i)] != Role::none; }
  bool task(int i, int32_t kind) const { return man(i).task == kind; }
  bool sent_forward(int i) const { return s.before->sent_forward == s.player(i); }
  bool held_up_front(int i) const { return !s.in_play && s.restart == 4 && s.told(15, s.player(i)); }   // 0x1405CD780
  const RowPlace& row(ShapeRow r) const { return shape.row(Phase::defending, r); }
  float slack(int i) const { return d.last[at(i)].row == kBack ? 3.0f : 0.0f; }
  float ball_squared(int i) const { return level_squared(man(i).place, s.ball); }

  uint8_t men_of_roles(ShapeRow r) const;
  uint8_t men_now(int32_t r) const;
  uint8_t defenders_wanted() const;
  uint8_t midfielders_wanted() const;
  uint8_t at_other_side() const;
  uint8_t near_line(int32_t side) const;
  float share_up_front(int i) const;
  float share_in_defence(int i) const;
  int32_t row_of_wide_man(int i);
  void one_of_two_wide_men();
  bool best_placed_defends() const;
  bool crossed(int a, int b) const;
  bool may_change(int i) const;
  int partner(int i) const;
  float reach(int i) const;
  void note_wide(int i, bool back, float share) {
    if (d.wide_count < 2) d.wide[at(d.wide_count++)] = {i, back, share};
  }
};

// On the pitch, by their roles. 0x14063FA70
uint8_t Duties::men_of_roles(ShapeRow r) const {
  uint8_t n = 0;
  for (int i = 0; i < kShapeMen; ++i) n += plays(i) && row_of(shape.roles[at(i)]) == r;
  return n;
}
uint8_t Duties::men_now(int32_t r) const {
  uint8_t n = 0;
  for (int i = 0; i < kShapeMen; ++i) n += man(i).on_pitch && d.now[at(i)].row == r;
  return n;
}

// 0x1405CD0F0
uint8_t Duties::defenders_wanted() const {
  const uint8_t own = men_of_roles(ShapeRow::defence);
  if (s.needs_goals) return std::min<uint8_t>(own, 3);
  const uint8_t with_one = own + (s.one_more_back && own < 5);
  if (s.anchor && (tune().plain_rows || tune().anchor_counts)) return with_one;
  uint8_t forwards = 0;   // of the other team, 0x1405CD050
  for (Role r : s.other_roles) forwards += r >= Role::second_striker && r <= Role::centre_forward;
  int32_t n = with_one;
  if (s.attack_level < 1) n = std::max(n, forwards + 1);
  else if (s.attack_level > 2 && forwards < n) n = forwards < own - 1 ? own - 1 : forwards;
  return static_cast<uint8_t>(std::min(n, 5));
}

// 0x1405CD320
uint8_t Duties::midfielders_wanted() const {
  uint8_t n = men_of_roles(ShapeRow::midfield);
  if (s.attack_level == 0) n += 2;
  else if (s.attack_level == 1 && s.before->row(Phase::attacking, ShapeRow::attack).men_on_pitch > 1) ++n;
  for (int i = 0; i < kShapeMen; ++i)
    if (man(i).on_pitch && may_come_inside(s, i) && row_number(shape.roles[at(i)]) == kMiddle && d.home[at(i)].row == kBack) --n;
  return n;
}

// Men of the other team who stand behind the own defence or at most twelve metres before it, and one more. 0x1405CD220
uint8_t Duties::at_other_side() const {
  uint8_t n = 1;
  for (const ShapeOther& other : s.others) n += other.on_pitch && ahead_of(s.own_lines().back, other.place.x, -12.0f, -s.up);
  return n;
}

// Men of a team within ten metres of the own offside line. 0x1405CD460
uint8_t Duties::near_line(int32_t side) const {
  uint8_t n = 0;
  for (int i = 0; i < kShapeMen; ++i) {
    const ShapeOther& other = s.others[at(i)];
    const bool own = side == s.side;
    n += (own ? man(i).on_pitch : other.on_pitch) && std::fabs(s.own_lines().offside - (own ? man(i).place.x : other.place.x)) < 10.0f;
  }
  return n;
}

// How much a wide forward belongs to the front row, 0 to 1. 0x14063F490
float Duties::share_up_front(int i) const {
  const RowPlace& front = row(ShapeRow::attack);
  const float middle = between(front.front, front.back, 50.0f), ball = s.up * s.ball.x, aside = std::fabs(s.ball.z), centre = s.pitch.middle + 2.0f;
  const float by_ball = ramp_down(ball, middle + 5.0f, middle + 15.0f);
  if (sign(shape.formation[0][at(i)].z) == sign(s.ball.z * s.up)) {
    const float share = ramp_down(ball, middle - 2.0f, middle + 6.0f);
    return share >= 0.5f ? share : share + ramp_down(aside, 2.0f, centre) * 100.0f * (0.5f - share) / 100.0f;
  }
  return std::max(std::min(ramp_up(aside, centre, s.pitch.half_width - 7.0f) * 0.5f + 0.5f, by_ball), ramp_down(ball, 0.0f, s.pitch.middle));
}

// How much a wide midfielder belongs to the midfield and not to the defence. 0x14063F760
float Duties::share_in_defence(int i) const {
  const float box = s.pitch.penalty_area_x, ball = s.ball.x * s.up, back = row(ShapeRow::defence).back;
  const float deep = ramp_down(ball, 18.0f - box, 8.0f), high = std::fmax(deep, ramp_down(ball, 0.0f, box));
  float share;
  if (sign(shape.formation[0][at(i)].z) == sign(s.ball.z * s.up)) {
    const float front = row(ShapeRow::midfield).front;
    share = ramp_down(ball, front, front + 12.0f);
    if (deep > share) share += (deep - share) * (ramp_down(std::fabs(s.ball.z), 2.0f, s.pitch.middle + 2.0f) * 100.0f) / 100.0f;
  } else {
    const float way = std::sqrt(square(0.0f - s.ball.z) + square(s.up * back - s.ball.x));
    share = (deep - high) * (ramp_up(way, 18.0f, 35.0f) * 100.0f) / 100.0f + high;
  }
  const float least = ramp_down(ball, back + 10.0f, back + 24.0f);
  return share > least ? share : least;
}

// 0x1405CCD50
int32_t Duties::row_of_wide_man(int i) {
  if (!s.in_play && s.phase == Phase::defending && s.restart >= 3 && s.restart <= 5) {
    note_wide(i, true, 1.0f);
    return kBack;
  }
  if (row_number(shape.roles[at(i)]) == kFront && s.up * s.ball.x >= 0.0f) {
    const float share = share_up_front(i);
    note_wide(i, false, share);
    return share <= (d.last[at(i)].row == kMiddle ? 0.5f : 0.6f) ? kFront : kMiddle;
  }
  const float share = share_in_defence(i);
  note_wide(i, true, share);
  return share <= (d.last[at(i)].row != kBack ? 0.5f : 0.4f) ? kMiddle : kBack;
}

// With four defenders only one of two wide men falls back. 0x1405CC390
void Duties::one_of_two_wide_men() {
  if (men_of_roles(ShapeRow::defence) < 4) return;
  int a = kShapeMen, b = kShapeMen;
  for (int i = 0; i < kShapeMen && b == kShapeMen; ++i) {
    if (!man(i).on_pitch || !may_come_inside(s, i)) continue;
    if (d.home[at(i)].row != kBack) return;
    (a == kShapeMen ? a : b) = i;
  }
  if (b == kShapeMen) return;
  float share = 0.0f;
  for (size_t k = 2; k-- > 0;)
    if (d.wide[k].man == b) share = d.wide[k].share;
  d.wide = {}, d.wide_count = 0;
  // The one who was there before stays. The original asks this of the second man only.
  const bool second = (d.last[at(a)].row != kBack && d.last[at(b)].row == kBack) || s.up * man(a).place.x > s.up * man(b).place.x;
  const int back = second ? b : a, other = second ? a : b;
  d.home[at(back)].row = kBack, d.home[at(other)].row = kMiddle;
  note_wide(back, true, share), note_wide(other, true, 0.4f);
}

// 0x1405CE150
void Duties::rows_at_home() {
  if (s.told(16)) d.wide = {}, d.wide_count = 0;
  std::vector<Keyed> men;
  int wide = 0;
  for (int i = 0; i < kShapeMen; ++i) {
    Seat& home = d.home[at(i)];
    home.row = row_number(shape.roles[at(i)]);
    if (home.row == kNoRow) continue;
    float across = shape.formation[0][at(i)].z;
    if (shape.sent_forward == s.player(i) || held_up_front(i)) {
      home.row = kFront;
    } else if (may_come_inside(s, i)) {
      home.row = row_of_wide_man(i), ++wide;
      across = across <= 0.0f ? -10000.0f : 10000.0f;
    }
    men.push_back({i, across});
  }
  if (wide >= 2) one_of_two_wide_men();
  sort_by_key(men);
  std::array<int8_t, 4> count{};
  for (const Keyed& m : men) d.home[at(m.man)].from_left = count[at(d.home[at(m.man)].row)]++;
}

// The original goes three times over the same table; the others of its tables were meant, and keep men who have left. 0x1405CC1A0
void Duties::drop_men_who_left() {
  for (int pass = 0; pass < 3; ++pass) {
    for (int i = 0; i < kShapeMen; ++i) {
      if (man(i).on_pitch) continue;
      const Seat left = d.now[at(i)];
      for (Seat& other : d.now)
        if (other.row == left.row && left.from_left < other.from_left) --other.from_left;
      d.now[at(i)] = {kNoRow, 0};
    }
  }
}

// The man who stays before the defence goes by the ball and the own rows. 0x1405CFFE0
void Duties::screening_men() {
  const TeamLines& own = s.own_lines();
  const float ball = s.ball.x * s.up, front = s.up * own.front, middle = s.up * own.middle, back = own.back * s.up;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!plays(i) || !task(i, kTaskStayBefore)) continue;
    int32_t& row_now = d.now[at(i)].row;
    bool few = false;
    if (s.counts_men) {
      int all = 0;
      for (int k = 0; k < kShapeMen; ++k) all += plays(k);
      const int defenders = men_of_roles(ShapeRow::defence);
      if (all <= defenders) {
        row_now = kBack;
        return;
      }
      few = all <= defenders + men_of_roles(ShapeRow::midfield);
    }
    const int32_t last = d.last[at(i)].row, home = d.home[at(i)].row;
    if (last != kNoRow && (s.since_touch < 10 || static_cast<uint32_t>(man(i).task_frames) < static_cast<uint32_t>(2 * static_cast<int32_t>(s.rate)))) {
      row_now = last;   // the original looks at no other man then
      return;
    }
    const auto past = [&](float from, float to, float percent) { return (to - from) * percent / 100.0f + from <= ball; };
    if (ball >= front) {
      row_now = few || (last == kMiddle && home == kMiddle ? front + 5.0f : front) > ball ? kMiddle : kFront;
    } else if (ball >= middle) {
      const float percent = last == kFront && home == kFront ? 100.0f - tune().front_to_middle : last == kMiddle && home == kMiddle ? 100.0f : 50.0f;
      row_now = few || !past(middle, front, percent) ? kMiddle : kFront;
    } else if (ball < back) {
      row_now = kBack;
    } else {
      const float percent = last == kMiddle && home == kMiddle ? 50.0f - tune().middle_to_back : last == kBack && home == kBack ? 100.0f : 50.0f;
      if (past(back, middle, percent)) {
        row_now = kMiddle;
      } else if (15.0f - s.pitch.penalty_area_x > ball && ball > s.before->row(Phase::defending, ShapeRow::midfield).back - (last == kMiddle ? 0.0f : -2.0f)) {
        row_now = kMiddle;
      } else {
        const bool room = defenders_wanted() < man(i).rank_from_line;
        row_now = room && ahead_of(s.up * row(ShapeRow::defence).back, man(i).place.x, slack(i) + 8.0f, s.up) ? kMiddle : kBack;
      }
    }
  }
}

// The defender nearest to the ball and behind it: whether one of them is there already. 0x1405CD7C0
bool Duties::best_placed_defends() const {
  float best = 500.0f;
  int who = kShapeMen;
  const float back = row(ShapeRow::defence).back;
  for (int i = 0; i < kShapeMen; ++i) {
    const float x = man(i).place.x * s.up;
    if (!plays(i) || x > s.ball.x) continue;   // the original compares with the ball's place on the pitch, whichever way the team plays
    if (task(i, kTaskStayBefore) && d.now[at(i)].row != kBack) continue;
    const float way = std::sqrt(square(man(i).place.z * s.up - s.ball.z) + square(x - back));
    if (best > way) best = way, who = i;
  }
  return who != kShapeMen && d.now[at(who)].row == kBack;
}

// 0x1405CF310
void Duties::pick_defenders() {
  const uint8_t have = men_now(kBack);
  uint8_t wanted = defenders_wanted(), taken = 0;
  const uint8_t need = wanted - have;
  const uint32_t left_before = d.left_out;
  d.left_out = 0;
  const bool crowded = near_line(1 - s.side) >= near_line(s.side) && near_line(1 - s.side) != 0, restart = !s.in_play && (s.restart == 3 || s.restart == 4);
  const float back = row(ShapeRow::defence).back, band = std::fabs(row(ShapeRow::midfield).back - back) / tune().line_to_midfield + 1.5f;
  const auto one_less = [&] { wanted -= s.one_more_back; };
  for (int i = 0; i < kShapeMen; ++i) {
    if (!plays(i) || d.home[at(i)].row != kBack || d.now[at(i)].row == kBack) continue;
    if (task(i, kTaskStayBefore) || sent_forward(i) || held_up_front(i)) {
      one_less();
      continue;
    }
    if (!restart) {
      const bool far_back = wanted >= man(i).rank_from_line;
      if (crowded && std::fabs(man(i).place.z - s.real_ball.z) > slack(i) + 20.0f) {
        if (!far_back) {
          one_less();
          continue;
        }
      } else if (!far_back) {
        const float margin = (left_before >> i & 1) != 0 || d.last[at(i)].row == kNoRow ? 0.0f : band;
        if (ahead_of(s.up * back, man(i).place.x, margin + 12.0f, s.up)) {
          d.left_out |= 1u << i;
          one_less();
          continue;
        }
      }
      if (s.one_more_back && wanted < man(i).rank_from_goal) {
        --wanted;
        continue;
      }
    }
    d.now[at(i)].row = kBack, ++taken;
    if (s.needs_goals && taken >= need) break;
  }
  if (tune().counts_forwards) wanted = std::min(wanted, at_other_side());
  if (wanted <= have + taken) return;

  const uint8_t missing = wanted - have - taken;
  const bool settled = best_placed_defends();
  std::vector<Keyed> men;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!man(i).on_pitch || sent_forward(i) || held_up_front(i) || (!s.secures_result && d.home[at(i)].row == kFront)) continue;
    float way = s.one_more_back ? std::sqrt(man(i).goal_squared) : man(i).from_line;
    if (!s.one_more_back) {
      const Role role = shape.roles[at(i)];
      if (role == Role::defensive_midfielder) way -= 3.0f;
      else if (role == Role::side_midfielder || role == Role::attacking_midfielder) way += 3.0f;
      else if (role <= Role::full_back) way -= 7.0f;
    }
    men.push_back({i, way - slack(i)});
  }
  sort_by_key(men);
  uint8_t added = 0;
  std::vector<int> later;
  for (const Keyed& m : men) {
    const int i = m.man;
    if (!plays(i) || d.now[at(i)].row == kBack || shape.roles[at(i)] >= Role::attacking_midfielder || task(i, kTaskStayBefore)) continue;
    if (settled && 21.0f - slack(i) > std::fabs(man(i).place.z - s.ball.z) && ahead_of(s.ball.x, man(i).place.x, slack(i) + 6.0f, s.up)) {
      later.push_back(i);
      continue;
    }
    d.now[at(i)].row = kBack;
    if (++added >= missing) return;
  }
  for (int i : later) {
    d.now[at(i)].row = kBack;
    if (++added >= missing) return;
  }
}

// 0x1405CFC80
void Duties::pick_midfielders() {
  const uint8_t wanted = midfielders_wanted(), have = men_now(kMiddle), defenders = defenders_wanted(), there = men_now(kBack);
  const uint8_t open = static_cast<uint8_t>((defenders > there ? defenders - there : 0) + wanted - have);
  uint8_t added = 0;
  const auto free_to_go = [&](int i) { return plays(i) && !task(i, kTaskStayBefore) && !sent_forward(i) && !held_up_front(i) && d.now[at(i)].row > kMiddle && !(s.needs_goals && d.home[at(i)].row == kFront); };
  for (int i = 0; i < kShapeMen; ++i) {
    const int32_t home = d.home[at(i)].row;
    if (!free_to_go(i) || !(home == kMiddle || (s.attack_level < 2 && home != kBack))) continue;
    d.now[at(i)].row = kMiddle;
    if (++added >= open) break;
  }
  if (wanted <= added + have) return;
  const uint8_t missing = wanted - have - added;
  uint8_t more = 0;
  for (uint8_t rank = 0; rank < kShapeMen; ++rank) {
    for (int i = 0; i < kShapeMen; ++i) {
      if (man(i).rank_from_line != rank || !free_to_go(i) || !(s.secures_result || s.attack_level > 2 || d.home[at(i)].row != kFront)) continue;
      d.now[at(i)].row = kMiddle;
      if (++more >= missing) return;
    }
  }
}

void Duties::back_to_the_rest() {
  for (int i = 0; i < kShapeMen; ++i)
    if (plays(i) && d.now[at(i)].row > kMiddle && (shape.sent_forward == s.player(i) || d.home[at(i)].row == kFront)) d.now[at(i)].row = kFront;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!man(i).on_pitch) d.now[at(i)].row = kNoRow;
    else if (plays(i) && d.now[at(i)].row > kFront) d.now[at(i)].row = d.home[at(i)].row;
  }
}

// A defender by role who has no duty there comes back, when he is not at the ball or nobody else is there. 0x1405CDF30
void Duties::defenders_come_home() {
  int guests = 0, back = 0;
  if (s.needs_goals)
    for (int i = 0; i < kShapeMen; ++i) guests += d.home[at(i)].row != kBack && d.now[at(i)].row == kBack;
  const bool too_few = men_now(kBack) < defenders_wanted();
  for (int i = 0; i < kShapeMen; ++i) {
    if (d.home[at(i)].row != kBack || d.now[at(i)].row == kBack || !man(i).on_pitch || task(i, kTaskStayBefore) || sent_forward(i) || held_up_front(i)) continue;
    if (!too_few && ball_squared(i) < 100.0f) continue;
    if (s.needs_goals && guests <= ++back) break;
    d.now[at(i)].row = kBack;
  }
}

// Two men next to each other whose places lie the other way round than they stand. 0x1405CD5E0
bool Duties::crossed(int a, int b) const {
  if (!s.anchor || std::fabs(man(a).place.z - man(b).place.z) > 1.5f) return false;
  const Vec3 &to_a = shape.moved[0][at(a)], &to_b = shape.moved[0][at(b)];
  if (std::fabs(to_a.z - to_b.z) > 5.0f || std::fabs(to_a.x - to_b.x) < 2.0f) return false;
  return sign(to_a.x - to_b.x) == sign(s.up * man(a).place.x - s.up * man(b).place.x);
}

// How near to the ball he keeps the seat he has; farther, when he follows somebody close by.
float Duties::reach(int i) const {
  return d.now[at(i)].row == kBack && task(i, kTaskFollow) && man(i).follows < kPlayersOnPitch && man(i).followed_squared < 144.0f ? 24.0f : 15.0f;
}

// Who is the how manieth of his row, by where they stand. `settle`: near the ball two men keep the seats they have at home. 0x1405CE930
void Duties::seats(bool settle) {
  const float edge = s.up >= 1.0f ? -s.pitch.half_width : s.pitch.half_width;
  int screen = kShapeMen;
  std::vector<Keyed> men;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!man(i).on_pitch) continue;
    if (task(i, kTaskStayBefore)) screen = i;
    const float across = may_come_inside(s, i) ? (shape.formation[0][at(i)].z <= 0.0f ? -10000.0f : 100000.0f) : std::fabs(man(i).place.z - edge);
    men.push_back({i, across});
  }
  sort_by_key(men);
  std::array<int8_t, 4> count{};
  for (const Keyed& m : men)
    if (shape.roles[at(m.man)] != Role::none) d.now[at(m.man)].from_left = count[at(d.now[at(m.man)].row)]++;
  if (!settle) return;

  if (screen == kShapeMen) {   // or else the nearest to the ball within 24 metres
    float best = 576.0f;
    for (int i = 0; i < kShapeMen; ++i)
      if (man(i).on_pitch && (ball_squared(i) < best || (screen == kShapeMen && ball_squared(i) <= best))) best = ball_squared(i), screen = i;
  }
  for (int i = 0; i < kShapeMen; ++i) {
    Seat& mine = d.now[at(i)];
    const Seat& own = d.own[at(i)];
    if (!man(i).on_pitch || mine.row != own.row || mine.from_left == own.from_left || task(i, kTaskStayBefore) || screen == i) continue;
    const bool away = square(reach(i)) <= ball_squared(i);
    if (!away && !s.anchor) continue;
    for (int k = 0; k < kShapeMen; ++k) {
      if (!man(k).on_pitch) continue;
      const bool cross = crossed(i, k);
      if (!cross) {
        const float from = man(k).place.z, to = man(k).runs_to.z, here = man(i).place.z;
        const bool stays_aside = sign(to - from) != sign(here - from) || std::fabs(from - here) > std::fabs(to - here) || std::fabs(to - from) < 1.5f;
        if (stays_aside && (task(k, kTaskStayBefore) || screen == k)) continue;
      }
      Seat& other = d.now[at(k)];
      if (other.row != mine.row || other.from_left != own.from_left) continue;
      if ((cross || (away && square(reach(k)) <= ball_squared(k))) && std::fabs(man(i).place.z - man(k).place.z) <= 5.0f) std::swap(mine.from_left, other.from_left);
      break;
    }
  }
}

// The seats of home, moved to the right where somebody of another row has come in. 0x1405CC250
void Duties::seats_without_guests() {
  d.own = d.home;
  for (int32_t r : {kBack, kMiddle, kFront}) {
    if (men_of_roles(static_cast<ShapeRow>(r)) >= men_now(r)) continue;
    for (int i = 0; i < kShapeMen; ++i) {
      const Seat guest = d.now[at(i)];
      if (guest.row == d.home[at(i)].row || guest.row != r) continue;
      for (int k = 0; k < kShapeMen; ++k)
        if (d.now[at(k)].row == r && d.home[at(k)].row == r && guest.from_left <= d.home[at(k)].from_left) ++d.own[at(k)].from_left;
    }
  }
}

// Whether he can leave the duty he has. 0x1405CC6F0
bool Duties::may_change(int i) const {
  const ShapeMan& m = man(i);
  if (static_cast<uint32_t>(d.frames[at(i)]) < static_cast<uint32_t>(static_cast<int32_t>(s.rate * 0.625f + 0.5f))) return false;
  if (m.task == kTaskFollow) {
    if (m.next_task == kTaskNext50 || m.follows >= kPlayersOnPitch || s.others[at(m.follows % kShapeMen)].task != 0) return false;
  } else if (m.task != kTaskFree && m.task != 0) {
    return false;
  }
  const int32_t now = d.now[at(i)].row, home = d.home[at(i)].row;
  const float ease = (d.exchanged >> i & 1) != 0 ? tune().exchange_ease : 0.0f, ball = s.up * s.ball.x;
  if (now != kBack && ahead_of(m.place.x, s.ball.x, 7.0f - ease, s.up)) return true;
  if (tune().exchange_from_ball - ease > level(m.place, s.ball)) return false;
  if (now > kFront || home > kFront) return false;
  const auto& rows = s.before->rows[0];
  const float x = s.up * m.place.x;
  if (std::fabs(x - rows[at(now)].front) > std::fabs(x - rows[at(home)].front)) return true;
  if (home == kFront || ball > 10.0f - ease) return true;
  float ahead = tune().exchange_along, aside = tune().exchange_across;
  if (const int32_t who = s.toucher < kPlayersOnPitch ? s.toucher : s.receiver; who < kPlayersOnPitch) {
    if (std::fabs(math::wrapped_degrees(s.facing[at(who)] - (s.up < 0.0f ? 270.0f : 90.0f))) < 30.0f) ahead -= ease, aside -= ease;
  } else {
    const float part = ramp_up(s.other_to_ball, s.rate * 0.5f, s.rate * 2.0f) * ease;
    ahead -= part, aside -= part;
  }
  Vec3 place = m.place;
  for (int k = 0; k < kShapeMen; ++k)
    if (d.last[at(k)].row == d.last[at(i)].row && d.last[at(k)].from_left == d.last[at(i)].from_left) place = s.before->places[at(k)];
  return aside <= std::fabs(place.z - s.ball.z) || ahead <= std::fabs(place.x - s.ball.x);
}

// The man next to him who has his duty while he has the other's. 0x1405CCF40
int Duties::partner(int i) const {
  float best = 200.0f;
  int who = kShapeMen;
  const int32_t now = d.now[at(i)].row, home = d.home[at(i)].row;
  for (int k = 0; k < kShapeMen; ++k) {
    if (!plays(k) || d.now[at(k)].row != home || d.home[at(k)].row != now || now == home) continue;
    const float way = std::fabs(man(k).place.z - man(i).place.z);
    if (best > way) best = way, who = k;
  }
  return who;
}

// 0x1405CDA40
void Duties::exchange() {
  if (d.pause != 0) --d.pause;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!plays(i) || man(i).kept_by_referee || static_cast<uint32_t>(d.now[at(i)].row) >= static_cast<uint32_t>(d.home[at(i)].row) || d.pause != 0 || s.keeps_duties || !may_change(i)) continue;
    const int other = partner(i);
    if (other == kShapeMen || !may_change(other)) continue;
    std::swap(d.now[at(i)], d.now[at(other)]);
    d.pause = static_cast<int32_t>(s.rate * 3.125f + 0.5f);
    return;
  }
}

// Men of one row who stand in another order than at home change back when nothing keeps them. 0x1405CDBD0
void Duties::exchange_in_row() {
  const float back = s.own_lines().back;
  const bool deep = s.up * back > s.up * s.ball.x || std::fabs(s.ball.x - back) < 12.0f;
  uint32_t exchanged = 0;
  for (int32_t r : {kBack, kMiddle, kFront}) {
    if (r == kBack && deep) continue;
    std::vector<Keyed> men;
    uint32_t open = 0;
    int all = 0;
    for (int i = 0; i < kShapeMen; ++i) {
      const Seat& now = d.now[at(i)];
      if (now.row != r) continue;
      ++all;
      if (d.home[at(i)].row != r || d.own[at(i)].from_left == now.from_left || task(i, kTaskStayBefore) || s.keeps_duties || !may_change(i)) continue;
      men.push_back({i, static_cast<float>(d.own[at(i)].from_left)});
      open |= 1u << now.from_left;
    }
    if (all <= 1 || open == 0) continue;
    sort_by_key(men);
    size_t next = 0;
    for (int8_t seat = 0; seat < all; ++seat) {
      if ((open >> seat & 1) == 0) continue;
      const int i = next < men.size() ? men[next].man : 0;
      ++next;
      if (d.now[at(i)].from_left != seat) d.now[at(i)].from_left = seat, exchanged |= 1u << i;
    }
  }
  d.exchanged = exchanged;
}
}  // namespace

void keep_duties(const ShapeSight& sight, const TeamShape& shape, DefendingRows& rows) {
  for (int i = 0; i < kShapeMen; ++i) rows.frames[at(i)] += rows.now[at(i)].row != kNoRow;
  if (sight.restart_detail == 0 && (sight.part == 2 || (sight.part == 3 && sight.part_frames < 3 * static_cast<int32_t>(sight.rate)) || sight.step <= 20)) rows.started = false;
  Duties d(sight, shape, rows);
  d.rows_at_home();
  const bool runs = rows.started;
  if (!runs) rows.now = rows.home;
  d.drop_men_who_left();
  if (runs) {
    for (Seat& seat : rows.now) seat.row = kNoRow;
    d.screening_men(), d.pick_defenders(), d.pick_midfielders(), d.back_to_the_rest(), d.defenders_come_home();
    d.seats(false), d.seats_without_guests(), d.exchange(), d.seats(true);
    if (sight.tuning.exchanges_in_row) d.exchange_in_row();
  }
  rows.started = true;
  rows.last = rows.now;
}

}  // namespace pes::match
