// Where the block of a team stands: its defensive line, the rows before it and how far they reach to both sides.
// Source: PES2021.exe 1.01.00, 0x1405FBCB0, 0x1405FBE10 and what they call; each function names its own. Results are checked against the original to the last bit.
#include <algorithm>
#include <cmath>

#include "match/game_sort.h"
#include "match/section_reader.h"
#include "match/team_shape.h"
#include "math/ramp.h"

namespace pes::match {
namespace {
using math::ramp_down;
using math::ramp_up;

constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }
float length_of(const Extent& row) { return row.front - row.back; }

float way_home(const ShapeSight& s) { return s.up == -1.0f ? 90.0f : 270.0f; }   // 0x140A4DB20
float speed(const Vec3& v) { return std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z); }

// How much the man with the ball, or the one who gets it, threatens the line: 1 when he faces it. 0x1405F7A00
float threat(const ShapeSight& s, float line) {
  const float home = way_home(s);
  const bool comes = std::fabs(math::turn(home, math::wrapped_degrees(math::direction_degrees(s.ball_velocity)))) > 135.0f &&
                     speed(s.ball_velocity) > 30000.0f / (s.rate * 3600.0f) && s.ball_along > line + 4.0f;
  int32_t who = s.holder;
  if (who > 21) {
    if (comes) return 0.0f;
    who = s.receiver <= 21 ? s.receiver : s.other_nearest;
    if (who > 21) return 0.0f;
  }
  if (who / kShapeMen == s.side) return 0.0f;
  if (line > s.before->row(Phase::defending, ShapeRow::defence).back) return comes ? 0.5f : 1.0f;
  return ramp_down(std::fabs(math::turn(home, math::wrapped_degrees(s.facing[at(who)]))), 65.0f, 180.0f);
}

// A deep line comes out to four metres behind the ball when it is played or turned away from the goal. 0x1405EF910
float comes_out(const ShapeSight& s, float line) {
  if (!(line < 1.0f - s.pitch.penalty_area_x) || !(line < s.ball_along - 4.0f)) return line;
  const float behind_ball = s.ball_along - 4.0f;
  int32_t who = s.holder;
  if (who > 21) {
    const float way = math::wrapped_degrees(math::direction_degrees(s.ball_velocity));
    if (std::fabs(math::turn(way_home(s), way)) > 100.0f && speed(s.ball_velocity) > 5.555556f) return behind_ball;
    who = s.receiver;
  }
  if (who > 21) return line;
  return between(line, behind_ball, ramp_up(std::fabs(math::turn(way_home(s), s.facing[at(who)])), 100.0f, 135.0f) * 100.0f);
}

// 0x1405F9EB0: the defensive line, and the front row of a team without the ball.
void place_line(const ShapeSight& s, TeamShape& shape) {
  const ShapeTuning& t = s.tuning;
  const float goal = s.pitch.goal.line, box = s.pitch.penalty_area_x, height = s.numbers[2], level = static_cast<float>(s.attack_level);
  const int style = s.instructions[4];
  float shift = 0.0f;
  if (style == 1) shift = math::table_sine(ramp_down(height, 1.0f, 10.0f) * 90.0f, 1.0f) * 5.0f + t.line_by_press;
  else if (style == 0) shift = ramp_up(height, 1.0f, 10.0f) * -10.0f + t.line_by_zone;
  float full = (goal * 0.6f + t.line_full) + shift, least = (goal * -0.2f + t.line_least) + shift;
  if (s.in_play) {
    const float less = ramp_up(level, 2.0f, 3.0f) * t.line_all_out;
    full -= less, least -= less;
  }
  if (s.line_mode) full += t.line_in_mode, least += t.line_in_mode;
  float deepest = 1.0f - box;
  if (s.told(13)) deepest += 5.0f;
  float line = deepest - ((ramp_up(s.ball_along, least, full) * 100.0f) * (deepest + 5.0f)) / 100.0f;
  shape.wished_line = line;

  const float careful = ramp_down(level, 0.0f, 2.0f);
  bool done = false;
  if (!s.line_moves) {
    if (s.restart == Restart::goal_kick) {
      line -= careful * 5.0f;
    } else if (line > -box) {
      line = std::max(-box, line + ((level == 2.0f ? -5.0f : 0.0f) - ramp_down(level, 1.0f, 2.0f) * 3.75f));
    }
  } else if (s.line_given) {
    line = s.up * s.given_line + 15.0f, done = true;
  } else if (s.line_way >= 0.5f) {
    line += (s.line_way > 0.5f ? (s.line_way < 1.0f ? (s.line_way - 0.5f) + (s.line_way - 0.5f) : 1.0f) : 0.0f) * 15.0f, done = true;
  } else {
    line -= (s.line_way > 0.0f ? (s.line_way - 0.5f) * -2.0f : 1.0f) * 7.5f;
  }
  if (!done) {
    float behind = t.line_behind_ball;
    if (t.line_by_passer > 0) behind *= threat(s, line);
    line = std::min(line, behind + (s.in_play || s.restart != Restart::free_kick ? s.ball_along : s.restart_along));
    if (!s.secures_result) line = comes_out(s, line);
  }
  if (line > 0.0f) line = 0.0f;
  if (-s.pitch.goal_area_x > line) line = -s.pitch.goal_area_x;
  shape.row(s.phase, ShapeRow::defence).back = line;

  float front = between(style == 1 ? t.front_by_press : style == 0 ? t.front_by_zone : 0.0f, t.front_defending, careful * 100.0f);
  if (s.front_tier <= 0) front += 10.0f;
  else if (s.front_tier <= 3) front += 10.0f - 2.5f * static_cast<float>(s.front_tier);
  front = (front + line) - (static_cast<float>(s.numbers[3]) - 1.0f) * t.front_by_compactness;
  if ((s.follows_ball || s.restart == Restart::throw_in) && s.ball_along > front) front = s.ball_along;
  if (front > s.pitch.penalty_mark_x) front = s.pitch.penalty_mark_x;
  if (3.0f - s.pitch.middle > front) front = 3.0f - s.pitch.middle;
  shape.row(s.phase, ShapeRow::attack).front = front;
}

// 0x1405FB6F0: the front row of a team with the ball, and how far behind it the last row stays.
void place_attack(const ShapeSight& s, TeamShape& shape) {
  const ShapeTuning& t = s.tuning;
  const float box = s.pitch.penalty_area_x, length = s.long_kick_out ? std::fmin(t.block_length, 33.0f) : t.block_length;
  RowPlace& defence = shape.row(s.phase, ShapeRow::defence);
  RowPlace& attack = shape.row(s.phase, ShapeRow::attack);
  if (!s.in_play && s.restart == Restart::kick_off) {
    defence.back = t.kick_off_back, attack.front = length + t.kick_off_back;
  } else {
    float waits = 20.0f;   // after a kick-off the front row holds back for some seconds
    if (s.in_play) waits = ramp_down(static_cast<float>(s.since_kick_off), static_cast<float>(frames_of(300.0f, s.rate)), static_cast<float>(frames_of(480.0f, s.rate))) * 20.0f;
    float goes = ramp_up(s.ball_along, waits + (t.attack_from - box), box + t.attack_to);
    if (!s.in_play) goes = math::table_sine(goes * 90.0f, 1.0f);
    else if (t.attack_eases) goes = 1.0f - math::table_sine(goes * 90.0f + 90.0f, 1.0f);
    float front = between(ramp_up(static_cast<float>(s.attack_level), 0.0f, 4.0f) * 8.0f - 4.0f, box + 7.0f, goes * 100.0f);
    if (s.long_kick_out) {
      const float limit = std::max(s.other_offside_line(), s.up * s.ball.x);
      front = std::min(front, limit < 18.0f ? 20.0f : limit);
    }
    if (s.restart == Restart::goal_kick && front >= 12.0f) front = 12.0f;
    attack.front = front;
    const float share = s.line_moves ? s.line_way : s.in_play || s.restart != Restart::goal_kick ? t.attack_length : s.restart_kind == 1 ? t.attack_length_goal_kick : 0.5f;
    const float back = front + (-length - ((length * 0.5f - length) * (share * 100.0f)) / 100.0f);
    defence.back = std::min(std::max(-box, back), 2.0f);
  }
  if (-s.pitch.goal_area_x > shape.row(Phase::attacking, ShapeRow::defence).back) defence.back = -s.pitch.goal_area_x;
}

// 0x1405FB2D0, as the attacking team uses it
void place_rows_attacking(const ShapeSight& s, TeamShape& shape) {
  const ShapeTuning& t = s.tuning;
  const float box = s.pitch.penalty_area_x;
  auto& [defence, midfield, attack] = shape.rows[at(static_cast<int32_t>(s.phase))];
  const Extent& all = s.extents[kShapeRows];
  attack.back = attack.front - std::fmax(3.0f, length_of(s.extents[2])) * t.attack_depth;
  const float before_attack = attack.back - t.front_apart;
  defence.front = length_of(s.extents[0]) * 1.0f + defence.back;
  const float length = length_of(s.extents[1]) * 1.0f;
  const float stretch = all.front == all.back ? 0.0f : (attack.front - defence.back) / (all.front - all.back);
  const float in_proportion = attack.front - stretch * s.extents[1].to_forwards;
  const float share = s.in_play || s.restart != Restart::throw_in ? ramp_up(s.ball_along, -box - 10.0f, box) : t.between_rows_throw_in;
  midfield.front = between(in_proportion, before_attack, share * 100.0f);
  midfield.back = midfield.front - length;
}

// 0x1405FA990
void place_rows_defending(const ShapeSight& s, TeamShape& shape) {
  const ShapeTuning& t = s.tuning;
  const float box = s.pitch.penalty_area_x, level = static_cast<float>(s.attack_level), ball = s.ball_along;
  auto& [defence, midfield, attack] = shape.rows[0];
  const float front = shape.row(s.phase, ShapeRow::attack).front, line = shape.row(s.phase, ShapeRow::defence).back;
  float held = ramp_down(level, 2.0f, 4.0f);
  const float depth = std::fmax(3.0f, length_of(s.extents[2])) * 1.0f;
  attack.back = std::fmax(-s.pitch.middle - 12.0f, front - std::fmax(depth, ramp_down(ball, -box - 5.0f, -15.0f) * ((held * 100.0f * 5.0f) / 100.0f + 9.0f) + 5.0f));
  if (s.restart == Restart::corner) {
    midfield.front = midfield.back = -s.pitch.penalty_mark_x;
    return;
  }
  const bool stays = s.told(13), presses = s.told(11);
  const float seen = s.up * s.ball.x, offside = s.up * s.own_lines().offside;   // the ball before the team's own last man
  float share = s.instructions[4] == 1 ? 40.0f : between(t.midfield_share, t.midfield_share_near, ramp_down(seen, offside + 20.0f, offside + 30.0f) * 100.0f);
  if (presses) share = 40.0f;
  if (s.in_play) {
    share = share + (((ramp_up(seen, offside + 20.0f, offside + 30.0f) * ramp_up(level, 2.0f, 3.0f)) * 100.0f) * (50.0f - share)) / 100.0f;
    share = between(share, 40.0f, held * 100.0f);
  }
  if (stays) held = 0.0f;
  const float free_kick = s.restart == Restart::free_kick && s.restart_detail != 2 && !s.penalty_follows ? ramp_down(s.restart_along, -5.0f, 10.0f) : 0.0f;
  share = (share + free_kick * 20.0f) - ((1.0f - free_kick) * ramp_down(ball, 15.0f - box, -5.0f)) * t.midfield_share_deep;
  if (!presses) share = share <= 100.0f ? std::fmax(t.midfield_share - t.midfield_share_deep, share) : 100.0f;
  const bool short_goal_kick = s.restart == Restart::goal_kick && s.restart_kind == 0;
  if (short_goal_kick) share = std::fmin(30.0f, share);
  share = (share + held * t.midfield_by_level) - (ramp_down(ball, 2.0f - box, 8.0f - box) * t.midfield_share_box) * held;
  const bool anchored = s.anchor && t.anchor_counts;
  const float spread = ramp_up(length_of(s.extents[1]), 5.0f, 12.0f);
  if (anchored) share += spread * 10.0f;
  const float middle = between(line, front, share), behind = middle - t.row_overlap;
  midfield.front = middle;
  defence.front = std::fmin(between(line, behind, 50.0f), line + 3.0f);
  const float gap = std::fabs(defence.front - behind);
  float flat = ramp_down(seen, offside + 20.0f, offside + 40.0f) * t.midfield_flat;
  if (anchored) flat = spread * 0.65f + flat;
  float back = behind - std::fmax(ramp_up(std::fabs(s.ball.z), 10.0f, 22.0f) * 0.06f, flat) * gap;
  const float apart = presses ? 2.0f : short_goal_kick ? 5.0f : between(t.rows_apart, t.rows_apart_level, held * 100.0f);
  const float least = apart + line;
  if (least > back) {
    midfield.front = std::fabs(back - least) + middle;
    back = least;
  }
  if (s.line_given && s.up * back > ball + 6.0f) back = s.up * 6.0f + ball;
  midfield.back = back;
}

// The row of a man who runs with an opponent (task 50) drops with him. 0x1405F4F50
void drop_with_runner(const ShapeSight& s, TeamShape& shape) {
  float deepest = 200.0f;
  int who = kShapeMen;
  for (int i = 0; i < kShapeMen; ++i) {
    const ShapeMan& man = s.men[at(i)];
    if (!man.on_pitch || (man.task != 50 && man.next_task != 50)) continue;
    const float x = std::fmax(s.up * (man.task == 50 ? man.told_x : man.next_x), s.up * man.place.x);
    if (deepest > x) deepest = x, who = i;
  }
  if (who == kShapeMen) return;
  const int32_t row = s.before->seats[0][at(who)].row;
  if (row == 2) return;
  RowPlace& his = shape.rows[0][at(row)];
  const float was = his.back;
  if (!(was > deepest)) return;
  const float step = row == 1 ? std::fabs(was - s.before->row(Phase::defending, ShapeRow::defence).back) / s.tuning.line_step : 6.0f;
  his.back = std::fmax(-s.pitch.goal_area_x, step <= std::fabs(was - deepest) ? was - step : deepest);
  if (row != 0) return;
  const float moved = std::fabs(his.back - was);
  shape.rows[0][1].back -= moved;
  his.front -= moved;
}

// How far the midfield is back: of the three who are furthest, a hundred for each behind the row. 0x1405F80C0
float midfield_home(const ShapeSight& s, float row) {
  std::array<float, kShapeMen> home;
  int count = 0;
  for (int i = 0; i < kShapeMen; ++i) {
    if (!s.men[at(i)].on_pitch || s.before->seats[0][at(i)].row != 1) continue;
    const float x = s.men[at(i)].place.x * s.up;
    home[at(count++)] = row < x ? ramp_down(std::fabs(x - row), 2.0f, 8.0f) * 100.0f : 100.0f;
  }
  std::sort(home.begin(), home.begin() + count, std::greater<>());
  float sum = 0.0f;
  for (int i = 0; i < std::min(count, 3); ++i) sum += home[at(i)];
  return sum;
}

// Without its midfield the line stays further up. 0x1405EFBD0
void wait_for_midfield(const ShapeSight& s, TeamShape& shape) {
  if (!s.in_play && s.restart_detail == 0) return;
  RowPlace& defence = shape.rows[0][0];
  const float row = shape.rows[0][1].back;
  shape.midfield_home = midfield_home(s, row);
  const float up = ramp_down(shape.midfield_home, s.tuning.midfield_home, 200.0f) * (std::fabs(row - defence.back) / s.tuning.line_to_midfield);
  defence.front += up;
  defence.back = up + defence.back;
}
}  // namespace

ShapeTuning decode_shape_tuning(std::span<const uint8_t> section) {
  ShapeTuning t;
  const auto field = [&](size_t place) {
    SectionReader r(section);
    r.skip((place - 8) / 4);
    return r;
  };
  const auto real = [&](size_t place, float& v) { field(place).read(v); };
  real(12, t.attack_from), real(16, t.midfield_by_level), real(24, t.line_by_zone), real(28, t.line_by_press), real(32, t.line_all_out), real(36, t.line_in_mode);
  real(48, t.line_to_midfield), real(56, t.attack_to), real(108, t.front_by_compactness), real(124, t.side_by_compactness), field(160).read(t.widening_steps), real(172, t.row_overlap);
  real(208, t.pull_to_middle), real(212, t.midfield_share), real(216, t.midfield_share_near), real(220, t.midfield_share_deep), real(224, t.midfield_share_box), real(252, t.line_step);
  real(312, t.defence_depth), real(332, t.line_full), real(336, t.line_least), real(344, t.attack_length), real(348, t.attack_length_goal_kick), real(404, t.between_rows_throw_in);
  real(432, t.attack_depth), real(468, t.width_short_goal_kick), real(512, t.width_long_goal_kick), field(528).read(t.line_by_passer), real(532, t.kick_off_back), real(540, t.front_by_zone);
  real(544, t.front_by_press), real(548, t.front_defending), real(552, t.block_length), real(580, t.side_margin), real(584, t.line_behind_ball), real(608, t.midfield_flat);
  real(620, t.midfield_home), real(632, t.rows_apart), real(636, t.rows_apart_level), real(640, t.front_apart), real(676, t.widening_from), field(708).read(t.overlap_steps);
  field(736).read(t.side_shift_steps), real(740, t.side_shift), real(836, t.width_throw_in);
  real(40, t.width_goal_kick), field(176).read_flags(t.late_defenders), field(264).read_flags(t.plain_rows, t.anchor_counts, t.leans), real(268, t.lean_far), real(272, t.lean_near);
  bool unused[2] = {};
  real(276, t.lean_fades), real(280, t.lean_from), real(284, t.lean), field(308).read_flags(unused[0], unused[1], t.even_seats), real(340, t.width_share), real(352, t.width_of_three);
  real(356, t.width_of_four), real(360, t.width_of_five), real(536, t.width_near_line), real(644, t.gap_least), real(648, t.gap_goal_kick), real(652, t.gap_most);
  real(76, t.exchange_ease), real(192, t.exchange_from_ball), real(196, t.exchange_along), real(200, t.exchange_across), real(592, t.middle_to_back), real(596, t.front_to_middle);
  real(96, t.closes_gaps_at_line), real(180, t.trades_from), real(556, t.covers_in_midfield), real(560, t.covers_in_defence), field(680).read_flags(t.staggers_midfield), real(792, t.closes_gaps);
  field(660).read_flags(t.counts_forwards), field(716).read_flags(t.exchanges_in_row), field(672).read_flags(t.widens), field(868).read_flags(t.attack_eases);
  return t;
}

bool can_place_block(const ShapeSight& s) { return s.in_play || s.restart == Restart::kick_off; }

Extents extents_of(const TeamShape& shape, Phase phase) {
  Extents e;
  for (int i = 0; i < kShapeMen; ++i) {
    const Role role = shape.roles[at(i)];
    if (role == Role::none) continue;
    const Vec3& p = shape.formation[at(static_cast<int32_t>(phase))][at(i)];
    for (Extent* to : {&e[at(static_cast<int32_t>(row_of(role)))], &e[kShapeRows]})
      to->front = std::max(to->front, p.x), to->back = std::min(to->back, p.x), to->left = std::min(to->left, p.z), to->right = std::max(to->right, p.z);
  }
  for (int r = 0; r < kShapeRows; ++r) {
    if (e[at(r)].right == e[at(r)].left) e[at(r)].right = e[at(r)].left + 3.0f;
    e[at(r)].to_forwards = e[2].front - e[at(r)].front;
  }
  return e;
}

RowLists row_lists(const ShapeSight& s, const ShapePlaces& formation, TeamShape& shape) {
  RowLists lists;
  std::array<uint8_t, kShapeRows> on_pitch{};
  for (int i = 0; i < kShapeMen; ++i) {
    const Role role = s.roles[at(i)];
    if (role == Role::none) continue;
    const size_t r = at(static_cast<int32_t>(row_of(role)));
    lists[r].men[lists[r].count++] = {static_cast<uint8_t>(i), role, formation[at(i)].z};
    if (s.men[at(i)].on_pitch) ++on_pitch[r];
  }
  auto& seats = shape.seats[at(static_cast<int32_t>(s.phase))];
  for (size_t r = 0; r < kShapeRows; ++r) {
    RowList& list = lists[r];
    game_sort(list.men.data(), list.count, [](const RowMan& a, const RowMan& b) { return a.across == b.across ? a.role > b.role : a.across - b.across > 0.0f; });
    RowPlace& row = shape.rows[at(static_cast<int32_t>(s.phase))][r];
    row.men = list.count, row.men_on_pitch = on_pitch[r];
    for (uint8_t n = 0; n < list.count; ++n) seats[list.men[n].man] = {static_cast<int32_t>(r), static_cast<int8_t>(n)};
  }
  return lists;
}

void place_rows(const ShapeSight& s, TeamShape& shape) {
  const bool attacking = s.phase == Phase::attacking;
  if (attacking) place_attack(s, shape), place_rows_attacking(s, shape);
  else place_line(s, shape), place_rows_defending(s, shape);
  shape.line = shape.rows[0][0].back;
  if (attacking) return;
  if (s.since_kick_off > 4 * static_cast<uint32_t>(s.rate)) drop_with_runner(s, shape);
  wait_for_midfield(s, shape);
}

float side_by_compactness(const ShapeSight& s) {
  const float compact = s.numbers[3], most = s.tuning.side_by_compactness;
  if (compact > 5.5f) return -(compact < 10.0f ? (compact - 5.5f) / 4.5f * most : most);
  return (compact > 1.0f ? (compact - 5.5f) / -4.5f : 1.0f) * most;
}

int men_of_roles(const ShapeSight& s, const TeamShape& shape, ShapeRow row) {
  int n = 0;
  for (size_t i = 0; i < kShapeMen; ++i) n += s.men[i].on_pitch && shape.roles[i] != Role::none && row_of(shape.roles[i]) == row;
  return n;
}

void place_sides(const ShapeSight& s, TeamShape& shape) {
  const float half_width = s.pitch.half_width, goal_area = s.pitch.goal_area_half_width, box_side = s.pitch.penalty_area_half_width;
  const bool attacking = s.phase == Phase::attacking;
  const float aside = ramp_up(s.ball_side, 6.0f, box_side + 3.0f), ahead = ramp_up(s.ball_along, 10.0f, s.pitch.penalty_area_x * 0.75f);
  const float wider = side_by_compactness(s);
  for (int32_t r = 0; r < kShapeRows; ++r) {
    const Extent& e = s.extents[at(r)];
    const float half = (e.right - e.left) * 0.5f;
    float left = 0.0f, right = 0.0f;
    if (r == 0) {
      if (attacking) {
        right = between(half, 5.0f, aside * 100.0f);
        left = -half - ((between(box_side, half_width, 15.0f) - half) * (aside * 100.0f)) / 100.0f;
      }
    } else {
      float reach = half + wider, far, near;   // on the side away from the ball, and on its own
      if (r == 1) {
        far = between(reach, half_width * 0.75f, aside * 100.0f);
        near = reach - ((reach + goal_area) * (aside * 100.0f)) / 100.0f;
        if (attacking) {
          const float share = ahead * 100.0f, aim = between(goal_area, box_side, ahead * 40.0f);
          reach += ((aim - reach) * share) / 100.0f, far += ((goal_area - far) * share) / 100.0f, near += ((aim - near) * share) / 100.0f;
        }
      } else {
        far = between(goal_area, box_side, aside * 80.0f), near = goal_area * 0.5f;
        if (attacking) {
          const float share = ahead * 100.0f;
          reach += ((goal_area - reach) * share) / 100.0f, near += ((goal_area - near) * share) / 100.0f, far += ((goal_area - far) * share) / 100.0f;
        }
      }
      right = ((near - reach) * (aside * 100.0f)) / 100.0f + reach;
      left = -reach - ((far - reach) * (aside * 100.0f)) / 100.0f;
    }
    RowPlace& row = shape.row(s.phase, static_cast<ShapeRow>(r));
    const bool mirrored = s.up * s.ball_across > 0.0f;
    row.left = mirrored ? right * -1.0f : left, row.right = mirrored ? left * -1.0f : right;
  }
}

}  // namespace pes::match
