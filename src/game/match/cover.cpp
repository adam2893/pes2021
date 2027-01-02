#include "match/cover.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "match/ball_frame.h"
#include "match/delay.h"
#include "match/holder_sight.h"
#include "match/match_board.h"
#include "match/marking_rules.h"
#include "match/player_move_rules.h"
#include "match/section_reader.h"
#include "match/shape_helpers.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down;
using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

namespace {
constexpr int32_t kCornerTouch = 3, kFromCorner = 4;                         // kind and detail of the last touch of the ball
constexpr int32_t kRuns = 2, kWatches = 3, kTraps = 13, kHeldUp = 20;        // kinds of action (the third and the last name are guesses)
constexpr int32_t kDefence = 0, kMidfield = 1, kAttack = 2;                  // rows
constexpr float kBack = 270.0f;                                              // the way home in the places of a shape
constexpr float kHurries = 12.9f, kFirstAhead = 0.8f;                        // seconds for 100 metres; seconds

float off(float a, float b) { return std::fabs(turn(a, b)); }
float held_by(float v, float most) { return std::fabs(v) > most ? sign(v) * most : v; }

// Where he will be on the way he is on after so many frames, if he goes on as fast as that. 0x140A75740
Vec3 along_way(const Walker& he, const Vec3& from, int32_t frames, float metres, float rate) {
  if (!(((rate * 60.0f) * 60.0f) / 1000.0f * metres > 1.0f) || he.way.count < 2) return from;
  Vec3 place = from;
  for (int32_t n = he.next; n < he.way.count; ++n) {
    const Vec3& point = he.way.point[at(n)];
    const auto there = static_cast<int32_t>(level(place, point) / metres);
    if (frames > there) {
      place = point, frames -= there;
    } else {
      go_on(place, direction(place, point), static_cast<float>(frames) * metres);
      frames = 0;
    }
  }
  return frames > 0 ? he.way.point[at(he.way.count - 1)] : place;
}

}  // namespace

bool is_goal_side(const CloserSight& sight, int32_t man, bool before) {
  const WalkSight& w = sight.around();
  const ShapeSight& t = sight.team();
  const CoverTuning& cover = *sight.covering;
  const PitchMeasures& pitch = t.pitch;
  const float up = t.up, home = w.home_way();
  const Vec3& ball = t.ball;
  const int32_t me = t.player(man);
  if (w.walker(me).action == kHeldUp) return false;
  const float back = t.own_lines().back;
  const float less = (ahead_of(back, ball.x, 0.0f, up) ? ramp_down(std::fabs(back - ball.x), 0.0f, 12.0f) : 1.0f) * cover.less_at_line;
  const float way = direction(ball, {-(up * pitch.goal.line), 0.0f, 0.0f}), turned = ramp_up(angle(home, way), 20.0f, 45.0f), across = ball.z <= 0.0f ? 0.0f : 180.0f;
  const float way_in = turned_towards(way, across, off(way, across) * turned);
  Vec3 he = w.place(me);
  if (const int32_t whom = is_player(t.receiver) ? t.receiver : t.other_nearest; !is_player(t.holder) && is_player(whom)) {
    float frames = sight.defenders->men[static_cast<size_t>(whom)].to_ball;
    if (before) frames += static_cast<float>(w.frames(0.15f));
    const Vec3 line = place_on_line(sight, man, whom, 3.5f);
    go_on(he, direction(he, line), std::fmin(level(he, line), w.metres_at(kHurries) * frames));
  }
  const auto fan = [&](float to, float width, float length) { return in_fan(he, ball, to, width, length, 0.0f); };
  const float more = turned * cover.beaten_turned;
  return fan(home, cover.near_width - less, cover.near_length) || fan(way_in, cover.near_width - less, cover.near_length + more) || fan(home, cover.far_width - less, cover.far_length) ||
         fan(way_in, cover.far_width - less, cover.far_length + more);
}

namespace {

struct Covering : Marking {
  const CloserSight& c;
  const DefenderSight& d;
  const CoverTuning& cover;
  const CoverMemory& memory;
  const CoverPlan& last;
  CoverPlan now;
  const PitchMeasures& pitch;
  const Vec3& ball;                          // where everybody expects it
  const float ball_up, home;

  Covering(const CloserSight& sight, const CoverMemory& kept, MarkMemory& marks)
      : Marking(sight.marks(), marks), c(sight), d(*sight.defenders), cover(*sight.covering), memory(kept), last(kept.plan), pitch(t.pitch), ball(t.ball), ball_up(up * t.ball.x), home(w.home_way()) {}

  // A place on the pitch as one of the shape, or the other way round.
  Vec3 flipped(const Vec3& v) const { return {v.x * up, v.y * up, v.z * up}; }
  Vec3 told(int man) const { return flipped(shape.places[i(man)]); }
  Vec3 real(int man) const { return flipped(place(mine(man))); }
  int32_t first() const { return mine(now.first); }
  int seat(int man) const { return shape.seats[0][i(man)].from_left; }
  int men_of(int32_t r) const { return shape.rows[0][i(r)].men; }
  bool first_is_end(size_t side) const { return seat(now.first) == (side == 0 ? 0 : men_of(row(now.first)) - 1); }   // nobody of his row is beside him there
  bool ball_is_deep() const { return ball_up <= -28.0f; }
  bool on_pitch(int man) const { return w.on_pitch(mine(man)).takes_part; }
  bool had(int man, size_t side) const { return last.man[side] == man; }
  bool outermost(int man, bool near_ball) const { return outermost_of_row(t, shape, man, near_ball); }
  float seconds_for(float metres) const { return metres / w.metres_at(kHurries); }

  Vec3 first_soon() const;                                                  // 0x14062EF30
  int32_t row_before_him() const;                                           // 0x14062D350
  bool is_close() const;                                                    // 0x140632210
  float limit() const;                                                      // 0x14062D790
  bool high_ball(int32_t r) const;                                          // 0x14062FE40
  float side_share() const;                                                 // 0x14062EDC0
  float way_back(const Vec3& from) const;
  float metres_away() const { return side_share() * cover.metres_more + cover.metres; }   // 0x14062FE00
  Vec3 spot_of(size_t side) const;                                          // 0x14062F2B0
  void find_spots();                                                        // 0x140631DE0
  void comes_back(size_t side);                                             // 0x14062C5A0
  int32_t open_sides() const;                                               // 0x14062F8C0
  bool keeps_to_row(size_t side) const;                                     // 0x14062FF60
  bool takes_nearer() const;                                                // 0x1406309A0
  bool is_other_row(int man, size_t side) const;                            // 0x140630880
  bool stays_inside(int man, size_t side) const;                            // 0x140630BA0
  bool is_wing_of_row(int man, size_t side) const;                          // 0x140630D50
  bool leaves_back(int man, size_t side) const;                             // 0x140630E60
  bool is_far_back(int man, size_t side) const;                             // 0x140630780
  bool minds_row(int man, size_t side) const;                               // 0x140630040
  float does_else(int man) const;
  using Marking::knows;
  int neighbour(size_t side, bool keeps, int& nearest) const;
  int by_seat(size_t side) const;                                           // 0x14062E240
  int by_distance(size_t side) const;                                       // 0x14062D9A0
  void choose();                                                            // 0x140631CB0
  void settle(size_t side);                                                 // the last four steps
  void to_his_place(size_t side);                                           // 0x14062CCF0
  void with_line(size_t side);                                              // 0x140631160
  void inside_box(size_t side);                                             // 0x140631420
  void with_ball(size_t side);                                              // 0x14062D150
};

Vec3 Covering::first_soon() const {
  const int32_t frames = w.frames(kFirstAhead);
  const Vec3 b = is_player(t.holder) ? soon(t.holder, frames) : ball, &he = place(first());
  const float near = ramp_down(level(b, {-up * pitch.goal.line, 0.0f, 0.0f}), 20.0f, 30.0f);
  const Vec3 step = w.expected(first());
  Vec3 then = along_way(w.walker(first()), he, frames, std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z), t.rate);
  if (ahead_of(he.x, then.x, 0.0f, up)) then.x = he.x;
  Vec3 out = now.behind ? then : b;
  if (now.behind && ahead_of(b.x, out.x, 0.0f, up)) out.x = b.x;
  if (!now.behind && !ahead_of(out.x, then.x, 0.0f, up)) out.x = then.x;
  out.z = between(out.z, b.z, near * 100.0f), out.x = between(out.x, b.x, near * 100.0f);
  return out;
}

int32_t Covering::row_before_him() const {
  int32_t r = row(now.first);
  if (t.counts_men) {
    int men = 0;
    for (int n = 0; n < kShapeMen; ++n) men += on_pitch(n) && role(n) != Role::none;
    const int back = men_of_roles(t, shape, ShapeRow::defence);
    if (men <= back || men <= back + men_of_roles(t, shape, ShapeRow::midfield)) return r;
  }
  const TeamLines& lines = t.own_lines();
  if (r == kDefence) r = ball_up < up * lines.front && ball_up < up * lines.middle ? kDefence : kMidfield;
  if (r == kMidfield) {
    std::array<int, kShapeMen> men;          // the nearest to the own goal line first
    std::iota(men.begin(), men.end(), 0);
    const auto& along = w.kept->goal(-up).along;
    std::ranges::stable_sort(men, {}, [&](int n) { return along[i(mine(n))]; });
    const auto of_midfield = [&](int n) { return on_pitch(n) && row(n) == kMidfield; };
    const auto one = std::ranges::find_if(men, of_midfield);
    if (one != men.end()) {
      if (up * place(mine(*one)).x > ball_up) r = kDefence;
      if (*one == now.first)
        if (const auto next = std::find_if(one + 1, men.end(), of_midfield); next != men.end())
          if (const float x = up * place(mine(*next)).x; x > ball_up && std::fabs(x - ball_up) > 2.0f) r = kDefence;
    }
  }
  if (!ahead_of(lines.back, ball.x, last.row == kDefence ? 7.0f : 5.0f, up)) return kDefence;
  return r == kAttack && up * now.place.x < 3.0f ? kMidfield : r;
}

bool Covering::is_close() const {
  if (ball_up > 0.0f && ball_up > advance_limit() - (last.close ? 1.0f : 0.0f)) return false;
  return level(place(first()), ball) <= 25.0f;
}

bool Covering::high_ball(int32_t r) const {
  if (r != kDefence || t.real_ball.y < 1.5f || t.ball_height < 2.0f) return false;
  return off(wrapped_degrees(math::direction_degrees(t.ball_velocity)), home) <= 75.0f;
}

// Not farther from the own goal than this.
float Covering::limit() const {
  float x = now.row == kAttack ? shape.rows[0][1].front : defence().back;
  if (now.row == kDefence) {
    if (high_ball(kDefence)) {
      x += -9.0f;
    } else if (const float least = ball_up - 8.0f; x > least) {
      x -= std::fmin(std::fabs(x - least), 6.0f);
    }
  } else if (now.row == kMidfield) {
    const float line = shape.line_now, midfield = shape.midfield_now;
    float v = (line - midfield) * cover.midfield_to_line / 100.0f + midfield;
    if (std::fabs(static_cast<float>(static_cast<int32_t>(v - line))) < 3.5f) v = line + 3.5f;
    x = std::fmin(midfield, v);
  }
  return std::fmax(-pitch.goal_area_x - 1.0f, std::fmin(up * now.place.x - 3.0f, x));
}

float Covering::side_share() const {
  const float x = ramp_up(up * now.place.x, 1.0f - pitch.penalty_area_x, 11.0f - pitch.penalty_area_x), z = ramp_up(std::fabs(now.place.z), 5.0f, pitch.penalty_area_half_width);
  return std::fmin(1.0f, wing_share(pitch, ball, 6.0f) + std::fmin(1.0f, z * cover.far_at_side + x));
}

// Home, but near the own goal line more and more to the goal.
float Covering::way_back(const Vec3& from) const {
  const float share = ramp_up(std::fabs(from.x), pitch.penalty_area_x - 10.0f, pitch.penalty_area_x + 2.0f);
  if (!(from.x < 0.0f && share > 0.0f)) return kBack;
  return wrapped_degrees(((share * cover.turns_to_goal) * (direction(from, {-pitch.goal.line, 0.0f, 0.0f}) - kBack)) / 100.0f + kBack);
}

Vec3 Covering::spot_of(size_t side) const {
  Vec3 out = flipped(now.place);
  const float back = way_back(out);
  float metres = metres_away();
  if (high_ball(now.row)) metres += 3.0f;

  float way = wrapped_degrees(cover.way_beaten);
  if (now.behind) {
    way = wrapped_degrees(((cover.way_at_side - cover.way_inside) * (side_share() * 100.0f)) / 100.0f + cover.way_inside);
    const bool sent = is_player(t.holder) || (is_player(t.receiver) && w.kept->squared[i(t.receiver)] < 25.0f);
    if (now.row == kDefence && pitch.goal_area_half_width + 5.0f > std::fabs(ball.z) && sent) {
      if (t.since_kick_off < static_cast<uint32_t>(6 * static_cast<int32_t>(t.rate))) {
        way = wrapped_degrees(cover.way_beaten);
      } else {
        const float aside = ramp_up(angle(back, direction(flipped(ball), real(now.first))), 40.0f, 75.0f);
        way = wrapped_degrees(turned_towards(way, cover.way_beaten, angle(way, cover.way_beaten) * aside));
      }
    }
  }
  if (side == 0) way = -way;
  way = wrapped_degrees(way + back);
  if (out.z < 0.0f ? side == 1 : side == 0) {          // on the inner side of him
    const float turned = ramp_up(std::fabs(out.z), 10.0f, pitch.half_width - 5.0f) * cover.wing_turn;
    way = wrapped_degrees(way + (side == 0 ? -turned : turned));
  }
  go(out, way, metres);
  return out;
}

void Covering::find_spots() {
  const float highest = limit(), half = pitch.half_width - 2.0f;
  float with_him = 0;
  if (is_player(t.holder)) {
    const Vec3 step = w.expected(t.holder);
    const float across = ramp_up(std::fabs(step.z), w.metres_at(32.7f), w.metres_at(22.5f));
    with_him = math::table_sine(across * 90.0f, 1.0f) * cover.with_holder * ((turn(90.0f, math::direction_degrees(step)) < 0.0f ? -1.0f : 1.0f) * -1.0f * up);
  }
  const RowPlace &back = defence(), &midfield = shape.rows[0][1];
  const float least = std::fmin(up * now.place.x - 3.0f, (back.front - midfield.back) * 65.0f / 100.0f + midfield.back);
  for (size_t side = 0; side < 2; ++side) {
    Vec3 spot = spot_of(side);
    spot.z += with_him;
    if (std::fabs(spot.z) > half) spot.z = half * sign(spot.z);
    if (highest > spot.x) spot.x = highest;
    if (now.row == kAttack) spot.x = std::fmin(spot.x, midfield.front + cover.before_midfield);
    if (now.row == kMidfield && row(now.first) == kMidfield) {
      if (first_is_end(side)) spot.x += -5.0f;
      if (least > spot.x) spot.x = least;
    }
    now.spot[side] = spot;
  }
}

// The one on the inner side turns round him while he comes back from the wing.
void Covering::comes_back(size_t side) {
  if (!now.behind || (seat(now.first) != 0 && seat(now.first) != men_of(row(now.first)) - 1)) return;
  const Vec3 he = flipped(now.place);
  const bool right = he.z >= 0.0f;
  if (side == (right ? 1U : 0U)) return;
  const float wide = ramp_up(std::fabs(ball.z), 14.0f, 17.0f);
  if (wide <= 0.0f) return;
  const Vec3& end = w.walker(first()).way_end;
  const float near = ramp_down(level(place(first()), end), 7.0f, 15.0f);
  if (near <= 0.0f) return;
  float aside = turn(kBack, direction(flipped(ball), flipped(end)));
  const float ahead = ramp_down(off(kBack, direction(flipped(ball), real(now.first))), 90.0f, 110.0f);
  aside = side == 1 ? std::fmax(0.0f, aside) : std::fmin(aside, 0.0f);
  Vec3& spot = now.spot[side];
  float metres = level(he, spot), way = direction(he, spot);
  const float back = ramp_down(std::fabs(aside), 0.0f, 90.0f) * ahead;
  float share, to;
  if (back >= 0.5f) {
    share = ramp_up(back, 0.5f, 1.0f), to = right ? 200.0f : 340.0f;
  } else {
    share = ramp_down(back, 0.0f, 0.5f) - ramp_down(ball_up, -pitch.penalty_area_x, 7.0f - pitch.penalty_area_x), to = right ? cover.way_low : cover.way_high;
    if (share <= 0.0f) return;
  }
  way = turned_towards(way, to, ((off(to, way) * near) * share) * wide);
  metres = std::fmax(cover.least, metres - share * cover.comes_nearer);
  spot = he;
  go_on(spot, way, metres);
  spot.x = std::fmax(limit(), spot.x);
}

int32_t Covering::open_sides() const {
  int32_t open = 3;
  if (row(now.first) == now.row && now.row != kAttack && (now.row == kDefence || (c.closed_side == 2 && now.behind))) open = first_is_end(0) ? 2 : first_is_end(1) ? 1 : 3;
  const Vec3 he = flipped(now.place);
  const float from_goal = off(90.0f, direction({-pitch.goal.line, 0.0f, 0.0f}, he));
  const auto had_side = [&](size_t side) { return (last.sides >> side & 1) != 0; };
  if (from_goal > 55.0f - (had_side(0) ? 0.0f : 5.0f) && he.z < 0.0f) open &= ~1;
  if (from_goal > 55.0f - (had_side(1) ? 0.0f : 5.0f) && he.z >= 0.0f) open &= ~2;
  if (now.row == kDefence && !now.behind) return open;
  // He is there himself soon.
  const Vec3 &own = place(first()), &end = w.walker(first()).way_end;
  const float aside = angle(home, direction(own, end)), squared = square(own.x - end.x) + square(own.z - end.z);
  for (size_t side = 0; side < 2; ++side) {
    const float less = had_side(side) ? 0.0f : 1.2f;
    if (!(square(less + 4.0f) > squared || aside > 75.0f - (had_side(0) ? 0.0f : 5.0f))) continue;      // the original asks for the side 0 both times
    if (square(less + 2.7f) > level_squared(now.spot[side], flipped(end))) open &= ~(1 << side);
  }
  return open;
}

bool Covering::keeps_to_row(size_t side) const {
  return 5.0f - pitch.penalty_area_x <= up * now.place.x && (now.row != kMidfield || seat(now.first) != (side == 0 ? 0 : men_of(kMidfield) - 1)) && (up * t.own_lines().middle <= ball_up || now.behind);
}

bool Covering::takes_nearer() const {
  if (!cover.takes_nearer || now.row == kAttack) return false;
  const TeamLines& lines = t.own_lines();
  if ((ball_up > 0.0f && ahead_of(lines.back, ball.x, 12.0f, up)) || (now.row == kMidfield && ahead_of(lines.middle, ball.x, 0.0f, up))) return false;
  if (!ahead_of(lines.back, ball.x, 7.0f, up) || 4.0f - pitch.penalty_area_x > ball_up) return true;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && shape.plan_roles[i(n)] != Role::none && in_fan(place(mine(n)), ball, home, 70.0f, std::fabs(ball.x - lines.back) + 5.0f, 0.0f)) return false;
  return true;
}

bool Covering::is_other_row(int man, size_t side) const {
  if (std::fabs(now.place.z) > pitch.goal_area_half_width + 6.0f || row(man) == now.row) return false;
  const float first_z = up * now.place.z, z = up * place(mine(man)).z;
  return side == 1 ? first_z <= z : z < first_z;
}

bool Covering::stays_inside(int man, size_t side) const {
  if (row(man) != kDefence) return false;
  const bool outer = outermost(man, true);
  if (defence().men_on_pitch > 3 && outer) return false;
  if (5.0f - pitch.penalty_area_x > ball_up && std::fabs(ball.z) > pitch.penalty_area_half_width) return true;
  const Vec3& spot = now.spot[side];
  if (spot.x > 0.0f || (outer && spot.x > -10.0f)) return false;
  return pitch.penalty_area_half_width + 2.0f + (had(man, side) ? 1.2f : 0.0f) <= std::fabs(spot.z);
}

bool Covering::is_wing_of_row(int man, size_t side) const {
  if (pitch.half_width - 10.0f - (t.men[i(man)].task == Task::covers ? 2.0f : 0.0f) > std::fabs(now.place.z)) return false;
  if ((up * now.place.z >= 0.0f) != (side == 1)) return false;
  return row(man) == now.row && row(man) == row(now.first);
}

bool Covering::leaves_back(int man, size_t side) const {
  if (row(man) != kDefence) return false;
  const float more = had(man, side) ? 1.5f : 0.0f;
  const Vec3 spot = flipped(now.spot[side]);
  const Vec3 &own = place(mine(man)), &to = shape.places[i(man)];
  if (square(more + 12.0f) > level_squared(own, spot) || spot.x * up <= -28.0f || !ahead_of(t.own_lines().back, ball.x, more + 6.0f, up)) return false;
  return angle(home, direction(own, to)) <= 65.0f - (had(man, side) ? 4.0f : 0.0f) && more + 6.0f <= std::fabs(to.x - own.x) && more + 8.0f <= std::fabs(own.z - spot.z) &&
         square(more + 10.0f) <= level_squared(to, spot);
}

bool Covering::is_far_back(int man, size_t side) const {
  if (up * now.place.x > 0.0f || (had(man, side) ? 1.2f : 0.0f) + pitch.penalty_area_half_width > std::fabs(now.place.z) || row(man) != kDefence) return false;
  return !outermost(man, true);
}

bool Covering::minds_row(int man, size_t side) const {
  const int32_t r = row(man);
  if (high_ball(r) && ahead_of(ball.x, place(mine(man)).x, -7.0f, up)) return false;
  return keeps_to_row(side) || (r == kDefence && !ball_is_deep());
}

// What it costs that he does something else.
float Covering::does_else(int man) const {
  const int32_t action = w.walker(mine(man)).action;
  return action == kRuns || action == kWatches || action == kTraps ? 0.0f : 15.0f;
}

// Who stands beside the first man in the rows; `nearest`: who of the team belongs nearest to the spot. 255: nobody
int Covering::neighbour(size_t side, bool keeps, int& nearest) const {
  int found = kNone;
  float least = 10000.0f;
  const int his = seat(now.first), midfield = men_of(kMidfield);
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n)) continue;
    if (const float squared = level_squared(told(n), now.spot[side]); least > squared) least = squared, nearest = n;
    if (row(now.first) != now.row) continue;
    if (row(n) != now.row) {
      if (keeps || now.row != kDefence || row(n) != kMidfield) continue;
      if (his == 0 && seat(n) == 0) found = n;
      else if (first_is_end(1) && seat(n) == midfield - 1) found = n;
    } else if (!first_is_end(side) && seat(n) == (side == 0 ? his - 1 : his + 1)) {
      found = n;
    }
  }
  return found;
}

int Covering::by_seat(size_t side) const {
  const bool keeps = keeps_to_row(side);
  const float limit_x = shape.rows[0][i(now.row)].back;
  const Vec3& spot = now.spot[side];
  const Vec3 ball_here = flipped(ball);
  int nearest = kNone, chosen = kNone;
  const int beside = neighbour(side, keeps, nearest);
  float best = 200.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (role(n) == Role::none || n == now.first || now.man[0] == n || now.man[1] == n || !on_pitch(n) || t.told(15, mine(n)) || stays_inside(n, side)) continue;
    const bool kept = had(n, side);
    float less = kept ? 2.0f : 0.0f;
    if (row(n) == row(now.first) && first_is_end(side)) continue;
    const Vec3 to = told(n), own = real(n);
    const float metres = level(spot, to);
    bool from_attack = false;
    if (now.row == kMidfield && row(n) == kAttack) {
      if (t.instructions[5] == 0 && c.closed_side == 2) continue;
      from_attack = less + 5.0f > metres;
    }
    if ((keeps && !from_attack && row(n) != now.row) || is_wing_of_row(n, side)) continue;
    bool fits = false;
    if (now.behind) {
      fits = n == beside;
      if (row(now.first) == now.row && nearest == n && metres < 4.0f) {
        if (beside == kNone || beside == n) fits = true;
        else if (std::fabs(level(spot, told(beside)) - metres) > 5.0f && level_squared(real(beside), spot) > level_squared(own, spot)) fits = true;
      }
    }
    if (spot.x > limit_x && std::fabs(spot.x - limit_x) > (kept ? cover.past_row_kept : cover.past_row) && !from_attack) continue;
    if (fits) less += 2.0f;
    float cost = metres - less;
    if (cost > cover.reach) continue;
    if (fits) less += 4.0f;
    const float now_metres = level(own, spot);
    if (beside == n && fits && cost < 7.0f && now_metres < 7.0f) cost += -5.0f;
    // Whether he can be there before the ball: then he must not be far away.
    const float balls = seconds_for(level(spot, ball_here)), his = seconds_for(now_metres), more = kept ? t.rate / 6.0f : 0.0f;
    const bool in_time = more + balls > his ? std::fabs(his - balls) <= t.rate / 3.0f - more : true;
    if (shape.screening == mine(n) && ball_here.x > up * 10.0f + to.x) continue;
    if (in_time && now_metres - less > (angle(home, direction(own, spot)) >= 90.0f || now.behind ? cover.reach_now : 2.0f)) continue;
    if (is_far_back(n, side)) cost += 5.0f;
    cost += does_else(n);
    if (best > cost) best = cost, chosen = n;
  }
  return chosen;
}

int Covering::by_distance(size_t side) const {
  const bool keeps = keeps_to_row(side), nearer = takes_nearer();
  const Vec3 &spot = now.spot[side], first_place = flipped(now.place), goal{-up * pitch.goal.line, 0.0f, 0.0f};
  int chosen = kNone;
  float best = 200.0f, best_told = 200.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || t.told(15, mine(n)) || ((now.sides >> side & 1) == 0 && !is_other_row(n, side))) continue;
    const int32_t r = row(n);
    if ((r == row(now.first) && first_is_end(side)) || (keeps && r != now.row) || r == kAttack || is_wing_of_row(n, side) || now.man[0] == n || now.man[1] == n || n == now.first || role(n) == Role::none || stays_inside(n, side)) continue;
    if (minds_row(n, side)) {
      const float front = shape.rows[0][i(r)].front;
      if (spot.x > front && std::fabs(spot.x - front) > (w.walker(mine(n)).work != Task::covers ? 5.0f : 7.0f)) continue;
    }
    const Vec3 own = real(n), to = told(n);
    if (r == now.row && sign(spot.z - first_place.z) != sign(to.z - first_place.z) && !(nearer && level_squared(own, spot) <= level_squared(own, now.spot[1 - side]))) continue;
    const bool kept = had(n, side);
    float cost = level(spot, own);
    if ((r == kDefence && now.row == kMidfield && off(direction(to, spot), 90.0f) > (kept ? 5.0f : 0.0f) + 90.0f) || leaves_back(n, side)) continue;
    if (shape.screening == mine(n) && ball.x > up * 10.0f + to.x) continue;                            // here the original takes the ball as it is on the pitch
    if (kept) cost += -0.7f;
    if (first_place.x > own.x) cost += -1.5f;
    if (is_far_back(n, side)) cost += 5.0f;
    cost += does_else(n);
    if (ball_is_deep() && now.row == kDefence) {
      const Vec3& he = place(mine(n));
      if (level_squared(he, ball) > 1.44f && off(direction(he, goal), direction(ball, he)) > 130.0f) cost += 8.0f;
    }
    if (!(best > cost)) continue;
    const float metres = level(to, spot);
    if (std::fabs(best - cost) >= 3.0f || metres <= best_told || std::fabs(metres - best_told) <= 2.5f) best = cost, best_told = metres, chosen = n;
  }
  return chosen;
}

void Covering::choose() {
  const size_t ball_side = up * ball.z < 0.0f ? 0 : 1;
  for (const size_t side : {ball_side, 1 - ball_side})
    if ((now.sides >> side & 1) != 0)
      if (const int man = by_seat(side); man != kNone) now.man[side] = man;
  for (const size_t side : {ball_side, 1 - ball_side})
    if (now.man[side] >= kShapeMen)
      if (const int man = by_distance(side); man != kNone) now.man[side] = man;
}

// Where his team has him anyway, if that is not farther out.
void Covering::to_his_place(size_t side) {
  Vec3& spot = now.spot[side];
  const Vec3 to = told(now.man[side]), he = flipped(now.place);
  if (sign(spot.z) != sign(to.z) || std::fabs(to.z) > std::fabs(spot.z) || sign(he.z - spot.z) != sign(to.z - spot.z)) return;
  float metres = metres_away();
  if (high_ball(now.row)) metres += 3.0f;
  spot.z = to.z;
  const float back = way_back(he);
  if (cover.way_beaten > off(kBack, direction(he, spot))) {
    spot = he;
    go_on(spot, (side == 0 ? -cover.way_beaten : cover.way_beaten) + back, metres);
  }
  spot.x = std::fmax(limit(), spot.x);
}

void Covering::with_line(size_t side) {
  Vec3& spot = now.spot[side];
  const int man = now.man[side];
  if (row(man) == kDefence && !(defence().men_on_pitch > 3 && outermost(man, true)) && spot.x > shape.line) {
    const float share = ramp_down(ball_up, -pitch.penalty_area_x - 3.0f, 5.0f - pitch.penalty_area_x);
    spot.x = (((share * 0.8f) * 100.0f) * (spot.x - shape.line)) / 100.0f + shape.line;
  }
  if (now.row != kMidfield) return;
  const float z = told(man).z;
  const auto keep_near = [&](float most) { if (std::fabs(z - spot.z) > most) spot.z = sign(spot.z - z) * most + z; };
  keep_near(15.0f);
  if (row(man) == kMidfield && (side == 0 ? seat(man) == 0 && z <= spot.z : seat(man) == men_of(kMidfield) - 1 && spot.z <= z)) keep_near(8.0f);
}

void Covering::inside_box(size_t side) {
  const int man = now.man[side];
  if (row(man) != kDefence || (defence().men_on_pitch > 3 && outermost(man, false)) || pitch.penalty_area_half_width > std::fabs(ball.z)) return;
  const float share = ramp_up(ball_up, 6.0f - pitch.penalty_area_x, 16.0f - pitch.penalty_area_x);
  if (share >= 1.0f) return;
  now.spot[side].z = held_by(now.spot[side].z, ((pitch.half_width - pitch.goal_area_half_width) * (share * 100.0f)) / 100.0f + pitch.goal_area_half_width);
}

void Covering::with_ball(size_t side) {
  Vec3& spot = now.spot[side];
  const int man = now.man[side];
  const float z = told(man).z;
  if (std::fabs(z) > std::fabs(spot.z)) return;
  const float passed = ramp_up(ball_up - real(man).x, 6.5f, 14.0f) * ramp_up(ball_up - spot.x, 6.5f, 14.0f), out = ramp_up(ball_up, -pitch.penalty_area_x - 2.0f, 8.0f - pitch.penalty_area_x);
  spot.z = (((out * passed) * 100.0f) * (z - spot.z)) / 100.0f + spot.z;
}

void Covering::settle(size_t side) { to_his_place(side), with_line(side), inside_box(side), with_ball(side); }

}  // namespace

CoverTuning decode_cover_tuning(std::span<const uint8_t> defence_cover, std::span<const uint8_t> defence) {
  CoverTuning t;
  const auto field = [&](size_t place) {                // as in decode_mark_tuning()
    SectionReader r(defence_cover);
    r.skip((place - 8) / 4);
    return r;
  };
  field(12).read(t.turns_to_goal), field(16).read(t.beaten_turned), field(20).read(t.comes_nearer), field(28).read(t.with_holder), field(32).read(t.far_at_side), field(44).read(t.way_low), field(48).read(t.way_high);
  field(56).read(t.reach), field(60).read(t.reach_now), field(64).read(t.less_at_line), field(68).read(t.near_width), field(72).read(t.far_width), field(76).read(t.near_length), field(80).read(t.far_length);
  field(84).read(t.wing_turn), field(88).read(t.metres_more), field(92).read(t.way_at_side), field(96).read(t.way_inside), field(100).read(t.way_beaten), field(104).read(t.metres);
  field(112).read(t.past_row_kept), field(116).read(t.past_row), field(124).read_flags(t.takes_nearer), field(128).read(t.before_midfield), field(132).read(t.midfield_to_line), field(136).read(t.least);
  SectionReader r(defence);
  r.skip((140 - 8) / 4), r.read(t.waits);
  return t;
}

void cover_first_man(const CloserSight& sight, CoverMemory& memory, TeamOrders& orders) {
  const int32_t frame = sight.marks().frame;
  for (ManOrders& his : orders) {
    if (his.task == Task::covers) his.clear(frame);
    if (his.next_task == Task::covers) his.next_task = Task::none, his.next_place = {};
  }
  const WalkSight& w = sight.around();
  const ShapeSight& t = sight.team();
  if (w.touch_kind == kCornerTouch && w.touch_detail == kFromCorner && (pitch_area(t.pitch, t.ball.x, t.ball.z, static_cast<int>(t.up)) & kOtherPenaltyArea) != 0) return;

  MarkMemory marks = *sight.defenders->memory;
  Covering of(sight, memory, marks);
  CoverPlan& now = of.now;
  for (size_t n = 0; n < kShapeMen; ++n)
    if (t.men[n].task == Task::to_ball && t.player(static_cast<int>(n)) != t.nearest_to_ball) now.first = static_cast<int32_t>(n);
  if (now.first == kNobodyInShape && t.nearest_to_ball != kNobodyInShape) now.first = t.nearest_to_ball % kShapeMen;
  if (now.first == kNobodyInShape) {
    memory.plan = {};
    return;
  }
  now.behind = is_goal_side(sight, now.first, memory.plan.behind != 0), now.place = of.first_soon(), now.row = of.row_before_him(), now.close = of.is_close();
  if (now.close) {
    of.find_spots();
    for (const size_t side : {0U, 1U}) of.comes_back(side);
    now.sides = of.open_sides();
    of.choose();
    // A new man goes the later the less the two know each other.
    for (size_t side = 0; side < 2; ++side) {
      if (now.first != memory.had_first) memory.had[side] = kNobodyInShape, memory.waits[side] = 0;
      const int32_t man = now.man[side];
      if (memory.had[side] == man || man == kNobodyInShape) memory.waits[side] = std::max(0, memory.waits[side] - 1);
      else memory.waits[side] = static_cast<uint8_t>(static_cast<int32_t>(ramp_down(static_cast<float>(of.knows(man, now.first)), 10.0f, 50.0f) * of.cover.waits));
      memory.had[side] = man;
    }
    memory.had_first = now.first;
    for (size_t side = 0; side < 2; ++side) {
      const int32_t man = now.man[side];
      if (man == kNobodyInShape || memory.waits[side] != 0) continue;
      ManOrders& his = orders[static_cast<size_t>(man)];
      if (his.task != Task::covers && his.task != Task::marks && !outranks(Task::covers, his.task, w.men[static_cast<size_t>(man)])) continue;
      of.settle(side);
      const Vec3 place = of.flipped(now.spot[side]);
      if (his.task == Task::marks) his.next_task = Task::covers, his.next_place = place;
      else his.give(Task::covers, frame), his.place = place;
      his.next_648 = static_cast<int32_t>(side);
    }
  }
  memory.plan = now;
}

}  // namespace pes::match
