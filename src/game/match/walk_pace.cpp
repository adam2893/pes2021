// The pace of a man who holds the shape. The distance gives a first one; then rules one after the other make it one step faster or slower: what the ball does, who is behind him, the offside line.
// Source: PES2021.exe 1.01.00, 0x1409589F0 and the functions named in walk_pace_rules.h; the names of the rules are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (walk_live.py). Not included: the pace at a restart and in the training modes.
#include "match/walk_pace.h"

#include <algorithm>

#include "math/ramp.h"
#include "match/walk_pace_rules.h"

namespace pes::match {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

namespace {
// How badly he defends, 1 to 0; with the skill of bit 23 nobody does.
float defends_badly(const ShapeMan& he) { return he.switches_at_once ? 0.0f : ramp_down(static_cast<float>(he.defending), 55.0f, 65.0f); }

// Those of a side inside a box across the pitch. 0x140A4F950
int men_in(const WalkSight& s, int side, const Vec3& middle, float length, float width) {
  int n = 0;
  for (int32_t p = side * kShapeMen; p < (side + 1) * kShapeMen; ++p) {
    const Vec3& at = s.place(p);
    n += at.x > middle.x - length * 0.5f && length * 0.5f + middle.x > at.x && at.z > middle.z - width * 0.5f && width * 0.5f + middle.z > at.z;
  }
  return n;
}

// The next man of his row towards the side where the ball is; 255: there is none. 0x14063F2F0
int32_t neighbour_at_ball(const ShapeSight& t, const TeamShape& shape, int man) {
  const Seat seat = shape.seats[0][at(man)];
  if (seat.from_left < 0) return kNobodyInShape;
  const int way = t.up * t.ball.z - t.up * shape.places[at(man)].z >= 0.0f ? 1 : -1;
  if (seat.from_left == (way > 0 ? shape.rows[0][at(seat.row)].men - 1 : 0)) return kNobodyInShape;
  for (int k = 0; k < kShapeMen; ++k)
    if (t.men[at(k)].on_pitch && shape.roles[at(k)] != Role::none && shape.seats[0][at(k)].row == seat.row && shape.seats[0][at(k)].from_left == seat.from_left + way) return t.player(k);
  return kNobodyInShape;
}

// The ball goes up the pitch, or whoever has it runs there. 0x14095B060
bool ball_goes_forward(const WalkSight& s) {
  const ShapeSight& t = *s.team;
  if (t.holder >= kPlayersOnPitch) return level_squared(t.real_ball, t.ball) >= 6.0f && angle(direction(t.real_ball, t.ball), s.up_way()) <= 65.0f;
  const Vec3& v = t.holder_step;
  return angle(math::direction_degrees(v), s.up_way()) <= 65.0f && s.metres_at(22.5f) * 0.7f <= std::sqrt((v.x * v.x + v.y * v.y) + v.z * v.z);
}
}  // namespace

bool PaceRules::runs_long_enough() const { return up * t.ball.x <= -7.0f || t.since_kick_off > static_cast<uint32_t>(s.frames(4.0f)); }

int32_t PaceRules::frames_to(int32_t with_pace) const {
  const std::optional<float> seconds = times.seconds_to(target, with_pace);
  if (!seconds) return 0;
  const int32_t n = static_cast<int32_t>(t.rate * *seconds);
  return n < 0 ? 1 : n;
}

void PaceRules::start() {
  const float metres = std::sqrt(squared), weak = defends_badly(he());
  const bool crowded = s.mate_squared(man) < 36.0f;
  float from = t.has_ball ? s.tuning.sprint_from_with_ball : s.tuning.sprint_from;
  if (!t.has_ball && crowded) from = from + weak * 5.0f;
  pace = metres > from && angle(s.kept->goal(-up).ball_way, way) < 35.0f ? 4 : 3;
  if (s.men[at(man)].share < 0.5f) --pace;
  float walks = t.has_ball && !crowded && !stays_back() ? 6.0f : 2.0f;
  if (t.has_ball) {
    if (t.attack_level <= 2 && up * p.x > up * line() + 35.0f && level_squared(t.ball, p) > 1225.0f && he().rank_from_line < 6) walks = walks + 4.0f;
    if ((stays_back() || shape.overlapping != me) && up * p.x > up * target.x) walks = 0.0f;
  } else if (crowded) {
    walks = walks + weak * 6.0f;
  }
  if (!(walks + 2.0f <= metres)) pace = 1;
  else if (walks + 4.0f > metres) pace = 2;
  t.has_ball ? hold_back_with_ball() : hold_back();
  if (s.tuning.saves_on_time) until_ball_arrives();
}

// Without the ball: nobody hurries back while the play is far from his place.
void PaceRules::hold_back() {
  const float along = up * p.x;
  if (defends_in(ShapeRow::attack)) {
    const Vec3& b = t.real_ball;
    bool eager = true;
    if (along > up * b.x && std::fabs(b.x - p.x) > 18.0f && along > up * target.x && std::fabs(p.x - target.x) > 12.0f) eager = t.told(15, me);
    if (pace > 1 && !beyond_line(s, man, 1.0f) && level_squared(b, target) > 484.0f && square(16.0f - (eager ? 0.0f : 2.0f)) > squared) --pace;
    if (eager && pace > 1 && ahead(b.x, p.x, 10.0f)) --pace;
    return;
  }
  if (along <= target.x * up) return;
  const bool midfield = defends.row != 0;
  if (t.ball.x * up <= along - (midfield ? 7.0f : 15.0f)) return;
  if (!midfield && up * line() + 5.0f <= along) return;
  if (!(level(t.ball, target) <= (midfield ? 30.0f : 40.0f))) --pace;
}

// With the ball: the men behind it go back slowly.
void PaceRules::hold_back_with_ball() {
  if (pace == 1) return;
  const float faster = pace_now() == pace - 1 ? 2.0f : 0.0f;
  const bool back = angle(s.home_way(), way) < 65.0f;
  const Role role = shape.roles[at(man)];
  if ((role == Role::centre_back || role == Role::full_back || stays_back()) && back && level_squared(t.ball, target) > 25.0f) return;
  if (role == Role::centre_back && s.touch_detail == 3 && s.touch_kind != 1 && t.since_touch < s.frames(4.0f)) return;
  if (!back || (attacks.row == 0 && !ahead(t.ball.x, p.x, -2.0f - faster) && !ahead(t.own_lines().middle, p.x, -faster))) return;
  const float far = std::fabs(p.x - target.x), from_ball = std::fabs(p.x - t.ball.x), aside = std::fabs(p.z - target.z);
  int32_t most = 1;
  if (up * p.x > up * t.ball.x) most = far > 13.0f && from_ball > 15.0f ? 3 : far > 8.0f && from_ball > 10.0f ? 2 : 1;
  most = std::max(most, aside > 13.0f ? 3 : aside > 8.0f ? 2 : 1);
  if (pace > most) --pace;
}

// While nobody has the ball he goes only as fast as he must to be there before it is.
void PaceRules::until_ball_arrives() {
  if (pace <= 1 || !ball_is_free()) return;
  const Vec3& v = t.ball_velocity;
  const float speed = std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z) / t.rate;
  const int32_t arrives = (speed > 0.0f ? whole(level(t.real_ball, t.ball) / (speed * 0.6f)) : 10000) + s.tuning.ball_later;
  while (pace != 1) {
    const int32_t slower = pace - 1;
    if (frames_to(slower) >= (slower == pace_now() ? s.frames(0.6f) : 0) + arrives) break;
    pace = slower;
  }
}

// The same once the ball is before the own last line, by the time it needs to get to his place.
void PaceRules::in_time() {
  if (pace <= 1 || !(s.mate_squared(man) > 20.25f)) return;
  const Vec3& b = t.in_hands ? t.real_ball : t.ball;
  if (!(up * line() + 8.0f <= up * b.x)) return;
  const Vec3& v = t.ball_velocity;
  const float speed = std::sqrt(v.z * v.z + v.x * v.x) / t.rate, flies = level(t.real_ball, b);
  int32_t arrives = 0;
  if (!t.in_hands && ball_is_free()) {
    if (t.receiver < kPlayersOnPitch) arrives = whole(s.receiver_to_ball);
    else if (flies >= 2.5f) arrives = whole(flies / (speed * 0.8f));
  }
  const float metres = level(b, target);
  const float passed_on = ((ramp_up(metres, 17.0f, 30.0f) * 20.0f + 50.0f) * 1000.0f) / (t.rate * 3600.0f);
  const int32_t until = static_cast<int32_t>(t.rate) / 3 + arrives - static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(metres / passed_on)) * -1.4f);
  if (until < 0) return;
  if (!t.has_ball && angle(s.kept->goal(up).ball_way, way) < 35.0f) return;
  const int32_t early = t.has_ball ? -s.frames(0.3f) : 0;
  while (pace != 1) {
    const int32_t slower = pace - 1;
    if (early + frames_to(slower) >= (slower >= pace_now() ? s.frames(0.2f) : 0) + until) break;
    pace = slower;
  }
}

void PaceRules::walk_forwards() {
  if (pace <= 1 || !defends_in(ShapeRow::attack)) return;
  int32_t least = 1;
  if (pace >= 3 && up * p.x > up * target.x && up * p.x > up * t.ball.x && std::fabs(t.ball.x - p.x) > 18.0f && !t.told(15, me)) {
    const float far = std::fabs(p.x - target.x);
    least = far > 14.0f ? 3 : far > 12.0f ? 2 : 1;
  }
  if (!ahead(t.own_lines().middle, t.ball.x, -2.0f)) --pace;
  pace = std::max(pace, least);
}

// Across the pitch to the side of the ball: the outermost man of a row, and who has a gap beside him.
void PaceRules::run_to_side() {
  if (pace >= 4 || squared < 64.0f || (squared < 144.0f && pace >= 3)) return;
  const float to_ball = direction(p, t.ball);
  if (angle(way, to_ball) > 90.0f || angle(way, math::turn(90.0f, to_ball) > 0.0f ? 180.0f : 0.0f) > 35.0f) return;
  if (!outermost_of_row(t, shape, man, true)) {
    if (!(std::fabs(t.ball.z - target.z) <= 20.0f) && pace >= 3) return;
    const int32_t beside = neighbour_at_ball(t, shape, man);
    if (beside >= kPlayersOnPitch) return;
    const RowPlace& row = shape.rows[0][at(defends.row)];
    const float gap = row.men > 1 ? std::fabs(row.left - row.right) / static_cast<float>(row.men - 1) : 0.0f;
    if (!(gap * 1.1f <= std::fabs(p.z - s.place(beside).z))) return;
  }
  ++pace;
}

void PaceRules::go_with_ball() {
  if (turns_from(s.up_way(), 65.0f)) return;
  if (ball_goes_forward(s)) {
    if (pace < 3 && up * t.ball.x > up * p.x) ++pace;
  } else if (pace > 1 && up * target.x > up * t.ball.x - 5.0f && up * target.x > 2.0f - t.pitch.penalty_area_x) {
    --pace;
  }
}

// The last man does not drop from the line alone, and comes up quickly.
void PaceRules::keep_last_line(bool always) {
  if (pace <= 1) return;
  const auto [last, second] = last_two(s, t.side);
  if (last != me || second >= kPlayersOnPitch || !(std::fabs(p.x - s.place(second).x) >= 3.0f)) return;
  if (!t.has_ball && !always && up * line() > up * target.x) --pace;
  else if (pace < 4 && angle(s.up_way(), way) < 55.0f) ++pace;
}

void PaceRules::let_line_wait() {
  if (pace <= 1 || !defends_in(ShapeRow::defence) || !(shape.midfield_home <= s.tuning.deep_midfield)) return;
  const float back = t.own_lines().back;
  if (std::fabs(p.x - back) > 3.0f || turns_from(s.home_way(), 75.0f) || std::fabs(target.z - p.z) > 10.0f || !(up * back <= up * t.ball.x - 5.0f)) return;
  const auto& rows = shape.rows[0];
  if (!ahead(between(rows[1].front, rows[0].back, 40.0f) * up, p.x, 0.0f)) --pace;
}

void PaceRules::drop_behind_ball() {
  if (pace >= 4 || defends_in(ShapeRow::attack) || !(angle(s.up_way(), way) >= 95.0f)) return;
  if (ahead(t.ball.x, p.x, 0.0f) && std::sqrt(squared) > 2.0f && ahead(target.x, t.ball.x, 0.0f)) ++pace;
}

// With enough of his own between the last line and him he takes his time to get back.
void PaceRules::trust_cover(bool in_hands) {
  if (t.secures_result || defends_in(ShapeRow::defence)) return;
  if (in_hands && !defends_in(ShapeRow::attack) && up * p.x > 10.0f && ahead(target.x, p.x, 5.0f)) return;
  if (turns_from(s.home_way(), 85.0f) || !ahead(t.ball.x, p.x, 0.0f)) return;
  // The box from the last line to him, moved into the pitch.
  const float end = t.pitch.goal.line, half = t.pitch.half_width, width = half + half;
  const float deep = std::fmax(0.0f, (up * p.x + 5.0f) - line() * up) + 0.0f, reach = deep * up * 0.5f, x = line() + deep * 0.5f * up;
  float front = reach + x, back = x - reach, right = width * 0.5f + t.ball.z, left = t.ball.z - width * 0.5f;
  const float length = std::fabs(front - back), across = std::fabs(right - left);
  if (front * up > end) front = end * up, back = end * up - length * up;
  if (-end > back * up) back = -(end * up), front = length * up - end * up;
  if (right > half) right = half, left = half - across;
  if (-half > left) left = -half, right = across + -half;
  Vec3 middle{(back + front) * 0.5f, 0.0f, (left + right) * 0.5f};
  const int mates = men_in(s, t.side, middle, deep, width);
  const float deeper = deep + 10.0f;
  middle.x = middle.x + up * 5.0f;
  const int others = men_in(s, 1 - t.side, middle, deeper, width);
  const float tired = ramp_down(static_cast<float>(he().condition), 20.0f, 40.0f);
  const float weak = ramp_down(static_cast<float>(he().defending), tired * 20.0f + 45.0f, tired * 15.0f + 60.0f);
  const int spare = static_cast<int>(static_cast<float>(t.attack_level == 0 ? 5 : t.attack_level == 1 ? 4 : 2) - weak * tired * 3.0f);
  const int behind = he().rank_from_line;
  if (behind <= spare + others || mates <= spare + others) return;
  const Vec3 before{target.x - deeper * 0.5f * up, 0.0f, target.z};
  if (men_in(s, t.side, before, deeper, width) < men_in(s, 1 - t.side, before, deeper, width) || pace < 2) return;
  --pace;
  if (behind - others - spare >= 2 && pace >= 2) --pace;
}

// A defender, when the strip where he belongs is busy and somebody of the others near it.
void PaceRules::close_strip() {
  if (pace >= 4 || !defends_in(ShapeRow::defence) || !(squared >= 25.0f)) return;
  const float ball = level_squared(t.ball, target);
  if (!(ball <= 625.0f) || (pace >= 3 && !(squared >= 100.0f && ball <= 484.0f)) || turns_from(s.home_way(), 80.0f)) return;
  const int32_t first = (1 - t.side) * kShapeMen;
  const auto to_target = [&](int32_t player) { return level_squared(s.place(player), target); };
  bool marked = false, close = false;
  const float metres = std::sqrt(squared);
  for (int32_t n = first; n < first + kShapeMen; ++n) marked |= to_target(n) < 144.0f, close |= t.others[at(n - first)].on_pitch && std::sqrt(to_target(n)) <= metres + 7.0f;
  if (!marked || !close) return;
  float edge = t.pitch.half_width, nearest = 200.0f;      // 0x140A71560
  int strip = 0;
  for (int k = 0; k < 33; ++k) {
    edge = edge - 2.0f;
    const float apart = std::fabs(target.z - edge);
    if (nearest <= apart) break;
    strip = k, nearest = apart;
  }
  uint8_t busy = 0;                          // it runs over, a fault of the original
  for (int k = std::max(strip - 1, 0); k <= std::min(strip + 1, 32); ++k) busy = static_cast<uint8_t>(busy + s.strips[at(k)]);
  if (static_cast<uint8_t>(2 * busy + 1) >= 80) ++pace;
}

void PaceRules::stay_near_defence() {
  if (pace <= 1 || t.part != 1 || !defends_in(ShapeRow::midfield)) return;
  if (he().follows < kPlayersOnPitch) {
    const float his = up * s.place(he().follows).x;
    if (up * p.x > his && his > up * target.x) return;
  }
  if (ahead(target.x, p.x, 5.0f) && !ahead(shape.stands[0], p.x, 8.0f)) --pace;
}

void PaceRules::leave_midfield() {
  if (pace < 4 && t.part == 1 && defends_in(ShapeRow::defence) && t.one_more_back && ahead(target.x, p.x, 6.0f) && ahead(shape.stands[0], p.x, 6.0f)) ++pace;
}

// A loose ball that one team will clearly get first: nobody runs away from it.
void PaceRules::by_first_at_ball() {
  if (pace <= 1 || !ball_is_free() || !(t.real_ball.y <= 2.0f) || t.since_touch < s.frames(0.5f)) return;
  const float ahead_by = static_cast<float>(s.frames(0.8f)), turned = angle(s.up_way(), way);
  if (joins_attack(s, man) ? !(ahead_by + t.other_to_ball > s.quickest_to_ball) && turned <= 80.0f : !(ahead_by + s.quickest_to_ball >= t.other_to_ball) && turned >= 100.0f) --pace;
}

// On his way back from an offside place he hurries; on the line he goes as fast as the man of the others who makes it.
void PaceRules::mind_offside() {
  if (pace == 4) return;
  const int32_t before = pace, now = pace_now();
  if (!(target.x * up < p.x * up) || !(std::fabs(p.x - target.x) >= 1.0f)) return;
  const float their_line = offside_line_soon(s, s.frames(1.0f));
  if (!ahead(their_line, p.x, (pace == now ? 0.0f : -2.2f) - 0.5f)) return;
  const bool offside = ahead(their_line, p.x, 1.0f);
  if (offside) pace = 3;
  if (pace < 4 && may_run_past(s, man, target) && ahead(their_line, p.x, 1.2f)) ++pace;
  if (s.at_their_line >= kPlayersOnPitch) return;
  if (angle(s.moves_to(s.at_their_line), s.up_way()) > 92.0f) {
    const float speed = std::fabs(s.expected(s.at_their_line).x);
    int32_t his = 0;
    if (s.walker(s.at_their_line).pace != 0 && per_frame(3.0f, t.rate) <= speed)
      his = speed > s.metres_at(12.9f) * 0.8f ? 4 : speed > s.metres_at(22.5f) * 0.8f ? 3 : speed > s.metres_at(32.7f) * 0.8f ? 2 : 1;
    if (his >= pace) {
      if (ahead(their_line, p.x, 0.0f) && his != 4) ++his;
      if (squared < 0.48999998f) his = 1;
      else if (squared < 3.2399998f && his > 2) his = 2;
      else if (squared < 9.0f && his > 3) his = 3;
      pace = his;
    }
  }
  if ((pace <= 2 && offside) || (pace >= 4 && !beyond_line(s, man, 1.0f))) pace = 3;
  if (squared < 0.64000005f && pace > 1 && before <= 2) pace = 1;
  if (squared < 2.25f && pace > 2 && before <= 2) pace = 2;
}

// The line drops together: nobody of it slower than its last man.
void PaceRules::drop_with_last() {
  if (t.part != 1 || !runs_long_enough() || pace >= 4 || !defends_in(ShapeRow::defence)) return;
  if (!ahead(target.x, p.x, 0.0f) || !(1.0f - t.pitch.goal_area_x <= p.x * up) || !(squared >= 0.36f) || turns_from(s.home_way(), 85.0f)) return;
  const int32_t last = last_two(s, t.side).first;
  if (last >= kPlayersOnPitch || last == me) return;
  const int32_t his = s.walker(last).pace;
  if (pace <= his) pace = squared < 0.25f ? std::min(his, 1) : squared < 1.0f ? std::min(his, 2) : squared < 6.25f ? std::min(his, 3) : his;
}

void PaceRules::push_up_together() {
  if (t.part != 1 || !runs_long_enough() || pace >= 4 || !defends_in(ShapeRow::defence) || !t.line_pushes) return;
  const auto [last, second] = last_two(s, t.side);
  const Role role = shape.roles[last < kPlayersOnPitch ? at(last % kShapeMen) : 0];
  if (last != me && !(role == Role::none && he().rank_from_line == 0)) return;
  if (second >= kPlayersOnPitch || !(up * p.x < 0.0f) || ahead(t.ball.x, target.x, 0.0f)) return;
  const float mate = s.place(second).x;
  if (!ahead(mate, p.x, -1.2f) && !ahead(target.x, p.x, -1.2f)) pace = std::fabs(p.x - mate) >= 3.5f ? 4 : 3;
}

void PaceRules::follow_up() {
  if (pace >= 4 || t.part != 1 || t.needs_goals || !defends_in(ShapeRow::midfield) || !runs_long_enough()) return;
  if (ahead(target.x, p.x, 3.0f) && level(t.ball, p) <= 40.0f && ahead(shape.stands[0], p.x, 15.0f) && 15.0f - t.pitch.penalty_mark_x <= up * p.x) ++pace;
}

int32_t holding_pace(const WalkSight& s, int man, const Vec3& target, RunTimes& times) {
  PaceRules r(s, man, target, times);
  const WalkTuning& use = s.tuning;
  const bool in_hands = s.team->in_hands || s.keeper_kicks_out;
  r.start();
  if (use.saves_on_time) r.in_time();
  if (use.forwards_walk) r.walk_forwards();
  if (use.runs_to_side) r.run_to_side();
  if (use.goes_with_ball && !s.team->line_to_ball) r.go_with_ball();
  if (use.keeps_last_line) r.keep_last_line(false);
  if (use.line_waits) r.let_line_wait();
  if (!in_hands) r.drop_behind_ball();
  if (s.team->told(15, r.me)) {
    r.pace = 1;
    r.mind_offside(), r.push_up_together();
    return r.pace;
  }
  r.trust_cover(in_hands), r.close_strip(), r.stay_near_defence(), r.leave_midfield();
  if (s.team->part == 1 && s.runs_free) r.pace = r.squared <= 4.0f ? 1 : r.squared <= 9.0f ? 2 : r.squared <= 25.0f ? 3 : 4;
  r.by_first_at_ball(), r.mind_offside(), r.drop_with_last(), r.push_up_together(), r.follow_up();
  return r.pace;
}

int32_t spared_pace(const WalkSight& s, int man, const Vec3& target, int32_t pace) {
  const ShapeSight& t = *s.team;
  const ShapeMan& he = t.men[at(man)];
  if (t.since_kick_off < 4 * static_cast<uint32_t>(t.rate)) return pace;
  constexpr int32_t kCarriesThrough = 54, kCovers = 58;   // kinds of work; names guess
  const Vec3& place = s.place(s.player(man));
  const float along = t.up * place.x;
  const Seat seat = s.seat(Phase::attacking, man);
  if (s.walker(s.player(man)).work == kCarriesThrough && s.men[at(man)].marks_closely && seat.row != static_cast<int32_t>(ShapeRow::attack) && he.follows < kPlayersOnPitch &&
      along > t.up * s.place(he.follows).x)
    return pace;
  if ((seat.row == 0 && !(along <= t.up * t.ball.x - 5.0f)) || !(along <= t.up * t.own_lines().offside + 35.0f)) return pace;
  const auto first = std::find_if(t.men.begin(), t.men.end(), [](const ShapeMan& m) { return m.task == kCovers; });
  const float defending = he.switches_at_once && first - t.men.begin() == man ? 99.0f : static_cast<float>(he.defending);
  const float tired = ramp_down(static_cast<float>(he.condition), 20.0f, 80.0f);
  const float spares = ramp_down(defending, tired * 20.0f + 45.0f, tired * 30.0f + 55.0f) * tired;
  if (spares == 0.0f) return pace;
  const float metres = level(place, target), from = spares * 15.0f;
  if (!(from + 3.0f <= metres)) return std::min(pace, 2);
  return from + 5.0f > metres ? std::min(pace, 3) : pace;
}

}  // namespace pes::match
