#include "match/marking.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/game_sort.h"
#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/marking_rules.h"
#include "match/section_reader.h"
#include "match/shape_helpers.h"
#include "match/team_tasks.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down;

namespace {
constexpr int32_t kPassTouch = 3, kRestartTouch = 5, kBallInRow = 4;         // kinds and details of the last touch of the ball
constexpr int32_t kTraps = 7, kFeints = 16, kPunts = 65;                     // kinds of action

bool touched_by_kick(int32_t kind) { return (kind >= 1 && kind <= 3) || kind == 16; }
bool stopped_ball(int32_t kind) { return kind >= 9 && kind <= 14; }          // 0x140A6CE00
bool means_to_kick(int32_t work) { return (work >= 18 && work <= 20) || work == 22 || work == 24 || work == 25; }
}  // namespace

MarkTuning decode_mark_tuning(std::span<const uint8_t> section) {
  MarkTuning t;
  const auto field = [&](size_t place) {                // the place as the original has it, eight bytes further on than in the section
    SectionReader r(section);
    r.skip((place - 8) / 4);
    return r;
  };
  field(8).read(t.angle_at_start), field(20).read(t.allows_offside), field(24).read(t.way_margin), field(56).read(t.user_keeps), field(60).read(t.user_keeps_ball_man), field(88).read(t.goal_margin);
  field(96).read(t.near_line), field(100).read(t.near_line_any_way), field(104).read(t.at_line), field(120).read(t.angle_kept), field(124).read(t.ahead_kept), field(128).read(t.side_kept);
  field(180).read(t.free_ball), field(200).read(t.angle), field(208).read(t.past_line), field(212).read(t.helper_ahead), field(216).read(t.past_mean), field(224).read(t.nearer_angle);
  field(244).read(t.reach), field(248).read(t.reach_ball_man), field(260).read(t.side_deep), field(272).read(t.past_mean_free), field(284).read_flags(t.covers_meanwhile);
  return t;
}

Marking::Marking(const MarkSight& sight, MarkMemory& memory) : s(sight), w(*sight.around), t(*w.team), shape(w.shape()), g(*sight.tuning), m(memory), up(t.up) {
  before.fill(kNone), old.fill(kNone), owner.fill(kNone), owns.fill(kNone), list.fill(kNone), candidate.fill(kNone);
  for (auto& of_man : helps)
    for (auto& of_opponent : of_man) of_opponent.fill(-1);
}

// ---- Questions about a player, the ball and the pitch.

bool Marking::is_ball_man(int32_t player) const {
  if (is_player(t.holder)) return t.holder == player;
  if (is_player(t.other_nearest)) return t.other_nearest == player;
  return s.kick_for == player;
}

bool Marking::busy(int32_t player) const {
  const int32_t action = w.walker(player).action;
  const MarkPlayer& he = s.players[i(player)];
  if (lies_or_falls(action) || action == 20 || action == 44 || action == 45) return true;
  return at_the_ball(action) && he.played > he.touch && he.busy_until != 0 && he.busy_until > w.frames(0.1f) + he.played;
}

bool Marking::ball_is_sent() const {
  int32_t who = ball_man();
  if (!is_player(who) && touched_by_kick(w.touch_kind) && s.touch_side != t.side) who = s.touched_by;
  return is_player(who) && sends_ball(w.walker(who).action) && s.players[i(who)].played < w.frames(0.2f) + s.players[i(who)].touch;
}

int Marking::first_marker(int opponent) const {
  for (int n = 0; n < kShapeMen; ++n)
    if (t.men[i(n)].on_pitch && old[i(n)] == opponent) return n;
  return kNone;
}

bool Marking::follows_forward(int man) const { return shape.home_rows[i(man)] != 0 || shape.sent_forward == mine(man); }

float Marking::open_angle(const Vec3& from, const Vec3& opponent) const {
  const Vec3 goal{-up * t.pitch.goal.line, 0.0f, 0.0f};
  const float into = from.x == opponent.x && from.z == opponent.z ? 0.0f : direction(opponent, from), metres = level(opponent, from), far = level_squared(opponent, goal);
  const float close = metres > 1.0f ? metres < 2.0f ? (metres - 2.0f) * -1.0f : 0.0f : 1.0f;
  float limit = 10.0f, aside = 0;
  if (far >= 1225.0f) limit = close * 50.0f + 60.0f, aside = angle(goal.x == from.x ? 0.0f : direction(from, {goal.x, 0.0f, from.z}), into);
  else {
    aside = angle(direction(opponent, goal), into);
    if (far >= 225.0f) limit = close * 50.0f + 30.0f;
  }
  return aside > limit ? std::fabs(math::turn(aside, limit)) : 0.0f;
}

float Marking::advance_limit() const {
  float limit = t.pitch.goal.line;
  if (!s.presses && t.since_kick_off >= static_cast<uint32_t>(7 * static_cast<int32_t>(t.rate))) {
    const bool high = t.instructions[4] != 0;
    const float low = high ? -8.0f : 20.0f;
    limit = ((high ? 22.0f : limit) - low) * (ramp(t.numbers[2], 0.0f, 10.0f) * 100.0f) / 100.0f + low;
  }
  switch (t.attack_level) {
    case 0: return limit - 40.0f;
    case 1: return limit - 30.0f;
    case 3: return limit + 20.0f;
    case 4: return limit + 30.0f;
    default: return limit;
  }
}

bool Marking::crosses(int man, int opponent, int other) const {
  const auto his_own = std::find(before.begin(), before.end(), other);
  return his_own != before.end() && cross(place(mine(man)), place(his(opponent)), place(mine(other)), place(his(static_cast<int>(his_own - before.begin()))));
}

bool Marking::in_way(int man, int opponent, int other) const {
  if (t.other_roles[i(other)] == Role::none || !t.men[i(other)].on_pitch) return false;   // the role of the opponent with the same number, as in the original
  const int32_t a = mine(man), h = mine(other), known = knows(man, other);
  const float late = ramp_down(static_cast<float>(known), 10.0f, 50.0f) * g.way_margin;
  const Vec3 from = place(a), here = place(h);
  Vec3 to = place(his(opponent)), there = plus(here, t.rate, w.expected(h)), then = plus(from, t.rate, w.expected(a));
  const Vec3 before_him{std::max(0.0f, 5.0f - late) * up + here.x, 0.0f, here.z}, behind_him{here.x - std::max(0.0f, 3.0f - late) * up, 0.0f, here.z};
  if (known < 70) {
    const auto shorten = [&](const Vec3& start, Vec3& end) {
      const float way = direction(start, end), metres = level(start, end);
      end = start, go(end, way, std::max(1.0f, metres - late));
    };
    shorten(from, to), shorten(here, there), shorten(from, then);
  }
  if (cross(from, to, before_him, behind_him) || cross(from, then, before_him, behind_him) || cross(here, there, from, then)) return true;
  return old[i(other)] != kNone && cross(from, to, here, place(his(old[i(other)])));
}

bool Marking::alone(int except, int opponent) const {
  const int32_t he = his(opponent);
  const Vec3 then = soon(he, w.frames(0.2f));
  if (then.x * up > up * limit_line() + 20.0f) return false;
  const auto sent = std::find_if(t.men.begin(), t.men.end(), [](const ShapeMan& man) { return man.task == Task::to_ball; });
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t p = mine(n);
    if (!t.men[i(n)].on_pitch || role(n) == Role::none || t.men.begin() + n == sent || (w.men[i(n)].marks_closely && w.walker(he).work != Task::base)) continue;
    const Vec3& here = place(p);
    const float metres = level(then, here), along = then.x * up, own = here.x * up, ahead = along - own;
    if (!(metres <= 20.0f && own <= along)) continue;
    const float open = ramp(open_angle(here, then), 0.0f, 22.5f);
    if (own <= along - (open * 5.0f + metres) && n != except) return false;
    if ((n != except || ahead >= 7.0f) && std::fabs(here.z - then.z) <= ramp(ahead, 3.0f, 8.0f) * 4.0f + 2.5f + ramp(ahead, 8.0f, 15.0f) * 5.0f) return false;
  }
  return true;
}

// ---- Questions about an opponent.

bool Marking::left_out(int opponent) const {
  const int32_t p = his(opponent);
  if (p == s.singled_out || owner[i(opponent)] != kNone || !t.others[i(opponent)].on_pitch) return true;
  const int32_t action = w.walker(p).action;
  const MarkPlayer& he = s.players[i(p)];
  if (lies_or_falls(action) && he.busy_until != 0 && he.busy_until > w.frames(0.3f) + he.played) return true;
  if (t.other_roles[i(opponent)] != Role::none) return false;
  if (action == kPunts || t.in_hands) return true;
  const float along = up * (w.expected(p).x * static_cast<float>(w.frames(0.42f)) + place(p).x);
  return along > up * t.lines[i(1 - t.side)].offside + 20.0f || along > up * t.ball.x + 20.0f;     // far behind his own last line
}

float Marking::danger(int opponent) const {
  const int32_t p = his(opponent);
  const Vec3& here = place(p);
  const float metres = level(here, t.ball);
  const auto of_way = [&] {
    const int32_t with_ball = ball_man();
    const float past = ramp_down(up * here.x - up * limit_line(), 8.0f, 15.0f);
    if (is_player(with_ball)) {
      const float meant = ramp_down(angle(s.players[i(with_ball)].wants_to, direction(place(with_ball), here)), 5.0f, 130.0f);
      const float close = ramp_down(metres, 20.0f, 40.0f);
      return std::max(close * past, close * meant * 0.8f);
    }
    const float close = ramp_down(metres, 10.0f, 25.0f);
    if (past != 0.0f) return past * close;
    const float way = here.x == t.ball.x && here.z == t.ball.z ? 0.0f : direction(t.ball, here);
    if (ramp(std::fabs(t.ball.z), 15.0f, 25.0f) == 0.0f) return close * ramp_down(angle(way, direction(t.ball, {limit_line(), 0.0f, 0.0f})), 40.0f, 90.0f);
    return close * ramp_down(std::fabs(math::turn(way, their_way())), 40.0f, 90.0f);
  };
  const float answer = of_way();
  if (t.instructions[5] == 0) return answer;
  const float inside = (here.z - t.ball.z) * sign(t.ball.z);
  const float here_counts = inside > -35.0f && inside < 3.0f ? inside < -30.0f ? (inside + 35.0f) / 5.0f : ramp_down(inside, -3.0f, 3.0f) : 0.0f;
  return std::max(ramp(std::fabs(t.ball.z), 10.0f, 20.0f) * here_counts * ramp_down(metres, 30.0f, 40.0f), answer);
}

bool Marking::is_free(int opponent, const Vec3& then) const {
  const int32_t with_ball = ball_man(), p = his(opponent);
  if (!is_player(with_ball)) return false;
  const float from_ball = level_squared(then, t.ball);
  const Vec3& ball_place = place(with_ball);
  if (level_squared(ball_place, then) > 225.0f && std::fabs(math::turn(w.on_pitch(with_ball).facing, direction(ball_place, then))) > 115.0f) return true;
  const MarkPlayer& he = s.players[i(with_ball)];
  const bool kicks = means_to_kick(he.next_kick);
  if (t.ball_height <= 1.5f && !t.told(11) && from_ball > 625.0f && !kicks && !s.others[i(opponent)].passes_and_goes) {
    const int marker = first_marker(opponent);
    if (!w.men[i(marker == kNone ? 0 : marker)].marks_closely) return true;     // nobody: the first man counts, as in the original
  }
  if (!(kicks && he.kicks_to == p) && from_ball > 1600.0f && (((pitch_area(t.pitch, t.ball.x, t.ball.z, static_cast<int>(up)) & kDeepWing) == 0 && !t.told(11)) || std::fabs(then.x - t.ball.x) > 30.0f)) return true;
  const int32_t pace = w.walker(p).pace;
  return !ahead_of(limit_line(), place(p).x, 0.0f, up) && (pace == 3 || pace == 4) && angle(s.players[i(p)].wants_to, their_way()) < 45.0f;
}

bool Marking::left_offside(int opponent, const Vec3& then) const {
  const int32_t p = his(opponent);
  if (p == t.holder || p == t.other_nearest || up * t.ball.x <= up * limit_line()) return false;
  const Vec3& here = place(p);
  const int mark = before[i(opponent)];
  float allowed = 0.0f;
  if (mark != kNone) {
    int32_t known = 99;
    for (int n = 0; n < kShapeMen; ++n)
      if (t.men[i(n)].on_pitch && row(n) == 0) known = std::min(known, knows(mark, n));
    allowed = ramp_down(static_cast<float>(known), 20.0f, 99.0f) * g.allows_offside;
  }
  bool free = is_free(opponent, then);
  if (is_player(ball_man())) {
    const float metres = level(t.ball, t.real_ball);
    const Vec3& v = t.ball_velocity;
    if (metres != 0.0f && std::max(metres / (std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z) / t.rate), 0.0f) > static_cast<float>(w.frames(0.65f))) free = true;
  }
  const bool sent = ball_is_sent();
  const uint32_t moment = static_cast<uint32_t>(6 * static_cast<int32_t>(t.rate));
  if (up * t.ball.x - 5.0f > up * then.x) {
    if (!ahead_of(limit_line(), here.x, -(allowed + g.past_line), up)) return true;
    if (up * limit_line() - 1.0f > up * here.x && angle(s.players[i(p)].wants_to, their_way()) < 80.0f) return true;
    // The third of this team from its own goal line, while the last of the others is this one.
    std::vector<Keyed> own, others;
    const KeptDistances::Goal& goal = w.kept->goal(-up);
    for (int n = 0; n < kShapeMen; ++n) own.push_back({n, goal.along[i(mine(n))]}), others.push_back({n, goal.along[i(his(n))]});
    sort_by_key(own), sort_by_key(others);
    const bool trap = (mark == kNone || mine(mark) == s.at_own_line) && others[0].man == opponent && up * place(mine(own[2].man)).x > up * here.x && free;
    if (trap && !sent) {
      if (!ahead_of(line, here.x, -g.past_mean, up)) return true;
      if (!ahead_of(place(mine(own[2].man)).x, limit_line(), -3.0f, up) && up * here.x < 0.0f && t.since_kick_off > moment) return true;
    }
  }
  if (t.line_pushes && !sent) {
    const float unmarked = mark == kNone ? 1.0f : 0.0f;
    if (defence().front - (unmarked + 1.0f) > then.x * up && !ahead_of(t.ball.x, then.x, 0.0f, up) && defence().back - (allowed + 0.0f) + unmarked > up * then.x && t.since_kick_off > moment) {
      const int32_t nearest = near(opponent, 0).player;
      const int man = mark != kNone ? mark : is_player(nearest) ? nearest % kShapeMen : kNone;
      if (man == kNone || row(man) != 0) return true;
      const ShapeMan& he = t.men[i(man)];
      if (he.task != Task::covers && he.next_task != Task::covers) return true;
      const float sent_to = he.next_task == Task::covers ? he.next_x : he.told_x;
      if (up * then.x <= defence().back - 1.0f + unmarked || up * sent_to <= defence().back - 2.0f + unmarked) return true;
    }
  }
  return !is_player(t.holder) && !ahead_of(line, then.x, -g.past_mean_free, up) && level_squared(t.real_ball, s.ball_in_8) > g.free_ball * g.free_ball;
}

float Marking::radius(int opponent) const {
  return t.told(13) || t.told(14, his(opponent)) || w.set_on == his(opponent) || after_corner(opponent) || t.attack_level >= 3 ? 35.0f : 20.0f;
}
float Marking::reach(int man, int opponent) const { return is_ball_man(his(opponent)) && s.men[i(man)].has_style_10 ? g.reach_ball_man : g.reach; }

bool Marking::runs(int opponent) const {
  const int32_t work = w.walker(his(opponent)).work, task = t.others[i(opponent)].task;
  return work != 4 && work != 5 && work != 89 && (is_run(task) || (task == 47 && s.others[i(opponent)].pulls_away));
}

// ---- Questions about a man and an opponent.

bool Marking::allowed(int opponent, int man) const {
  const int32_t p = his(opponent);
  if (s.men[i(man)].in_wall || s.men[i(man)].task == Task::in_wall || role(man) == Role::none) return false;
  const bool stays = t.told(11), at_ball = is_ball_man(p);
  if (after_corner(opponent) || role(man) != Role::centre_back || at_ball || shape.sent_forward == mine(man) || p == w.set_on || !stays) return true;
  return std::fabs(place(p).z) <= t.pitch.penalty_area_half_width || std::fabs(t.ball.x - place(p).x) >= 20.0f;
}

bool Marking::covers_box(int man, int opponent) const {
  if ((s.user_helps && w.men[i(man)].marks_closely) || !is_ball_man(his(opponent))) return false;
  const Vec3 then = soon(his(opponent), w.frames(0.1f));
  return 12.0f - t.pitch.penalty_area_x > then.x * up && t.pitch.penalty_area_half_width - 5.0f > std::fabs(then.z);
}

bool Marking::outruns(int man, int a, int b) const {
  const int32_t pa = his(a), pb = his(b);
  const Vec3 quick = w.expected(pb), other = w.expected(pa);
  const auto speed = [](const Vec3& v) { return std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z); };
  if (speed(quick) <= 100.0f / (t.rate * 12.9f) * 0.7f && w.walker(pb).pace < 3) return false;
  const float home = w.home_way();
  if (angle(quick.x == 0.0f && quick.z == 0.0f ? 0.0f : math::direction_degrees(quick), home) >= 75.0f) return false;
  const Vec3 &here = place(pa), &there = place(pb), &own = place(mine(man));
  const PitchMeasures& pitch = t.pitch;
  const float along = up * here.x, far = up * there.x;
  const int marker = first_marker(b);
  if (-pitch.penalty_area_x > along && pitch.penalty_area_half_width - 3.0f > std::fabs(here.z)) return false;
  if (marker != kNone && marker != man && open_angle(place(mine(marker)), there) == 0.0f) return false;
  if (far <= up * own.x || up * own.x + 8.0f <= far || (is_ball_man(pa) && 5.0f - pitch.penalty_area_x > along)) return false;
  if (up * limit_line() + 20.0f <= far) return false;
  const float turned = angle(w.moves_to(pa), home);
  if (pitch.penalty_area_half_width - 5.0f > std::fabs(here.z) && 10.0f - pitch.penalty_area_x > along && turned < 75.0f) return false;
  const float most = 100.0f / (t.rate * 22.5f), pace = speed(other);
  if ((most * 0.8f <= pace || w.walker(pa).pace == 4) && turned < 75.0f) {
    if (w.walker(pb).work != Task::overlaps && !runs(b)) return false;
    if (most * 0.9f <= pace && w.walker(pa).work != Task::base) return false;
  }
  return level_squared(there, here) < 225.0f || marker == man;
}

bool Marking::nearer(int man, int a, int b) const {
  const int32_t pa = his(a), pb = his(b);
  const float home = direction(t.ball, {-up * t.pitch.goal.line, 0.0f, 0.0f}), of_a = angle(home, w.kept->to_goal(pa, -up)), of_b = angle(home, w.kept->to_goal(pb, -up));
  const bool had = before[i(b)] == man, at_ball = is_ball_man(pa);
  const float metres = had ? 3.0f : 0.0f, degrees = had ? 10.0f : 0.0f;
  if (!(of_a + g.nearer_angle > degrees + of_b)) return false;
  const Vec3 &pos = place(pa), &other = place(pb);
  const float along = up * pos.x, his_along = up * other.x, side = std::fabs(pos.z);
  if (!(along > his_along - (metres + 5.0f)) || !((side - std::fabs(other.z)) * 0.7f + (along - his_along) > 0.0f)) return false;
  const float inside = t.pitch.penalty_area_half_width - 5.0f;
  if (!(inside + metres > std::fabs(other.z) || (side > inside - metres && !at_ball))) return false;
  if ((at_ball && all_forward() && row(man) == 0) || outruns(man, b, a)) return false;
  if (!at_ball || covers_box(man, a)) return true;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && t.men[i(n)].on_pitch && s.men[i(n)].presses != 0) return false;
  return true;
}

int Marking::helper(int man, int opponent, bool has_to_follow, bool always) const {
  if (after_corner(opponent)) return kNone;
  const float own = level_squared(place(his(opponent)), place(mine(man)));
  const bool at_ball = is_ball_man(his(opponent));
  for (int n = 0; n < kShapeMen; ++n) {
    const Neighbour& he = near(opponent, n);
    if (!is_player(he.player)) continue;
    if (he.distance_squared - own > 400.0f) break;
    const int q = he.player % kShapeMen;
    if (q == man || !t.men[i(q)].on_pitch) continue;
    int8_t& known = helps[i(man)][i(opponent)][i(q)];
    const int32_t task = t.men[i(q)].task;
    if (task != Task::marks && task != Task::to_ball && !outranks(Task::marks, task, w.men[i(q)])) {
      known = 0;
      continue;
    }
    if (!can[i(q)]) continue;
    if (has_to_follow && !may_follow(opponent, q, always)) {
      known = 0;
      continue;
    }
    if (known < 0) {
      const bool stands = row(q) == 0 || row(man) != 0 || line_men < 3 || up * line + static_cast<float>(g.helper_ahead) <= up * place(he.player).x;
      known = stands && !at_ball && (crosses(man, opponent, q) || in_way(man, opponent, q));
    }
    if (known != 0) return q;
  }
  return kNone;
}

bool Marking::may_follow(int opponent, int man, bool always) const {
  if (after_corner(opponent)) return true;
  const int32_t p = his(opponent), me = mine(man), his_row = row(man), level_now = t.attack_level;
  const PitchMeasures& pitch = t.pitch;
  const Vec3 &here = place(p), &own = place(me), &home = shape.places[i(man)];
  const bool forward = follows_forward(man), at_ball = is_ball_man(p), users = steered(man), had = before[i(opponent)] == man, has_him = old[i(man)] == opponent, screens = shape.screening == me;
  const bool at_once = t.men[i(man)].switches_at_once;
  float far = reach(man, opponent);
  if (t.instructions[4] <= 1) far = far * (his_row == 2 && forward && !screens && level_now >= 3 ? 3.0f : 1.5f);
  if (t.secures_result) far = far * 0.5f;
  const bool wide = his_row != 2 && role(man) == Role::full_back && !(pitch.penalty_area_half_width > std::fabs(t.ball.z)) && sign(t.ball.z) == sign(own.z);
  const float wing = wide ? ramp(std::fabs(t.ball.z), pitch.penalty_area_half_width - 2.0f, pitch.penalty_area_half_width + 2.0f) : 0.0f;
  bool anyhow = always;
  if (s.last_restart == Restart::throw_in) {
    if (his_row != 0 && t.others[i(opponent)].task == Task::supports_throw) {
      const float sent = up * s.others[i(opponent)].told_x;
      if (sent > t.restart_along - 4.0f || sent > (0.0f - pitch.penalty_area_x) * 40.0f / 100.0f + pitch.penalty_area_x) anyhow = true;
    }
    if (level_squared(here, home) > square((has_him ? 2.0f : 0.0f) + 8.0f)) return false;
  }
  if (users) {
    const float aside = own.z - here.z;
    if (std::fabs(aside) > 15.0f || square(own.y - here.y) + square(own.x - here.x) + aside * aside > 225.0f) return false;
  }
  const int32_t play_start = 5 * static_cast<int32_t>(t.rate);
  const Vec3 pace = w.expected(p);
  const auto reaches = [&] {                                  // he is not too far up the pitch
    const float limit = advance_limit(), mean = up * line;
    float border = shape.rows[0][1].back + (mean - defence().back);
    if (his_row == 0) border = mean;
    else if (his_row == 2 && limit > border + far && !screens) border = limit, far = 0.0f;
    if (!forward) border = mean;
    else if (screens && !at_ball) border = border + (mean - border) * 80.0f / 100.0f;
    if (!at_ball || (his_row != 0 && forward)) border = std::max(8.0f - pitch.penalty_area_x, border);
    if (wide && limit > border + far + wing * 5.0f) far = far + wing * 5.0f;
    const bool set_on_him = t.told(14, p), all = t.told(13);
    if (set_on_him) far = far + (his_row == 2 ? 25.0f : 2.0f);
    if (level_now < 3 ? all : his_row != 0 && forward) far = far + 25.0f;
    else if (level_now >= 3 && role(man) != Role::centre_back) far = far + 5.0f;
    if (w.set_on == p) far = far + 5.0f;
    if (at_ball && !t.secures_result) {
      if (his_row == 2) far = far + 4.0f;
      if (his_row != 0 && forward) {
        if (up * t.ball.x > pitch.penalty_area_x) far = far + 20.0f;
        if (((t.instructions[4] == 0 && !s.user_helps) || at_once) && w.play_frames < play_start) far = far + 10.0f;
      } else {
        far = std::min(wide ? 8.0f : 5.0f, far);
        if (set_on_him) far = far + 5.0f;
        if (s.user_helps && !users) far = std::min(2.0f, far);
      }
    }
    if (had) far = far + 2.0f;
    if ((all && his_row != 0 && forward) || users || static_cast<uint32_t>(w.frames(3.0f)) >= t.since_kick_off) return true;
    const float ball = up * t.ball.x, more = has_him ? 3.0f : 0.0f;
    if (!(ball > up * own.x - 3.0f + more) || (ball <= 15.0f - pitch.penalty_area_x + more && !at_ball)) return true;
    if ((w.play_frames < play_start || has_him) && ball + more > pitch.penalty_area_x && std::fabs(t.ball.z) + more > pitch.penalty_area_half_width) return true;
    return !((t.rate * pace.x * 0.5f + here.x) * up > border + far);
  };
  if (!anyhow && !reaches()) return false;
  if (!always) {
    const float aside = alone(man, opponent) ? 25.0f : t.told(14, p) ? 20.0f : w.set_on == p ? 25.0f : 15.0f;
    if (!users && !had && std::fabs(home.z - here.z) > aside && std::fabs(own.z - here.z) > aside && !at_ball) return false;
    if (his_row == 2 && t.needs_goals && (up * own.x > up * here.x || up * home.x - 5.0f > up * here.x)) return false;
  }
  if (at_ball || std::fabs(limit_line() - t.ball.x) >= 20.0f || pitch.goal_area_half_width - static_cast<float>(g.goal_margin) <= std::fabs(t.ball.z) || his_row != 0) return true;
  // A defender before the own goal does not let himself be pulled out of it.
  const float near_goal = ramp(up * t.ball.x, 5.0f - pitch.penalty_area_x, pitch.goal.line / -3.0f) * 8.0f + (had ? 3.0f : 0.0f);
  const float most = near_goal + 4.0f + (role(man) == Role::full_back ? 5.0f : 0.0f), aside = std::fabs(here.z - home.z);
  if (!(pitch.penalty_area_half_width > std::fabs(home.z) && aside > std::fabs(own.z - home.z) && aside > most)) return true;
  return !(std::fabs(t.rate * pace.z * 0.5f + here.z) > near_goal + pitch.goal_area_half_width);
}

bool Marking::better(int man, int other, int opponent) const {
  const std::array<int, 2> who{man, other};
  const int32_t p = his(opponent), ahead = static_cast<int32_t>(t.rate) / 6;
  const Vec3& here = place(p);
  const Vec3 then = soon(p, ahead), goal{-up * t.pitch.goal.line, 0.0f, 0.0f};
  const bool at_ball = is_ball_man(p), set_on_him = t.told(14, p), all = t.told(13), stays = t.told(11), close = at_ball || set_on_him;
  const float from_ball = ramp(level(then, t.ball), 20.0f, 40.0f), to_goal = direction(then, goal), side = sign(math::turn(their_way(), to_goal)), far = level_squared(here, goal);
  std::array<float, 2> score{}, metres{};
  for (size_t n = 0; n < 2; ++n) {
    const int32_t me = mine(who[n]), his_row = row(who[n]);
    const Vec3 soon_here = soon(me, ahead);
    Vec3 home = s.homes[i(who[n])];
    if (!close) {
      if (steered(who[n])) home = soon_here;
      else if (his_row != 0 && up * limit_line() + 15.0f > up * here.x) home.x = home.x + up * (all ? 20.0f : 15.0f);
    }
    metres[n] = level(soon_here, then);
    const float open = open_angle(place(me), here), from_him = soon_here.z == then.z && soon_here.x == then.x ? 0.0f : direction(then, soon_here);
    float& v = score[n];
    if (before[i(opponent)] == who[n]) {
      v = v + (all || his_row == 2 ? 1.5f : 3.0f);
      if (stays || set_on_him) v = v + 2.0f;
    }
    if (open != 0.0f) {
      v = v - 1.0f;
      const auto minus = [&](float a, float a0, float a1, float b, float b1, float c, float c1) { v = v - a * ramp(open, a0, a1) - c * ramp(open, b1, c1) - b * ramp(open, a1, b1); };
      if (t.line_pushes) v = v - ramp(open, 25.0f, 60.0f) * 14.0f - ramp(open, 60.0f, 120.0f) * 15.0f;
      else if (at_ball && far < 225.0f) minus(15.0f, 0.0f, 15.0f, 14.0f, 30.0f, 15.0f, 120.0f);
      else if (at_ball && far < 400.0f) minus(10.0f, 0.0f, 30.0f, 18.0f, 60.0f, 15.0f, 120.0f);
      else if (at_ball) minus(5.0f, 0.0f, 15.0f, 8.0f, 60.0f, 10.0f, 120.0f);
      else if (set_on_him) v = v - ramp(open, 15.0f, 60.0f) * 8.0f - ramp(open, 60.0f, 120.0f) * 10.0f;
      else {
        float some = 4.0f - (from_ball + from_ball), much = 10.0f - (from_ball + from_ball);
        if (alone(who[1 - n], opponent)) some = some + 2.0f, much = much + 5.0f;   // the other one is asked for him, as in the original
        v = v - some * ramp(open, 0.0f, 15.0f) - some * ramp(open, 15.0f, 40.0f) - much * ramp(open, 40.0f, 120.0f);
      }
    }
    const int32_t action = w.walker(me).action;
    if ((action == kFeints && s.players[i(me)].held_up) || action == 17 || action == 20 || action == 87 || sends_ball(action)) v = v - 5.0f;
    const float along = close ? ramp(std::fabs(here.x - soon_here.x), 2.0f, 5.0f) : ramp(std::fabs(here.x - soon_here.x), 3.0f, 8.0f), aside = std::fabs(here.z - soon_here.z);
    const float across = ramp(aside, along * 5.0f + 3.0f, along * 5.0f + 8.0f);
    if (!t.line_pushes) v = ramp_down(level(home, then), 10.0f, 20.0f) * (close ? ramp_down(open, 5.0f, 40.0f) : ramp_down(open, 5.0f, 60.0f)) * 10.0f + v - across * 10.0f;
    const float turned = math::turn(to_goal, from_him), back = std::fabs(math::turn(from_him, to_goal));
    if (side != sign(turned) && std::fabs(from_him) > 20.0f && back > 30.0f && !all) {
      const bool sharp = his_row != 2 && close;
      const float beside_him = sharp ? ramp(aside, 1.0f, 3.0f) : ramp(aside, 2.0f, 5.0f);
      v = v - ramp(back, 30.0f, 45.0f) * ramp(std::fabs(turned), 25.0f, 35.0f) * beside_him * (sharp ? 6.0f : 3.0f);
    }
  }
  float gain = (metres[1] - score[1]) - (metres[0] - score[0]);
  if (!can[i(man)]) gain = gain - 3.0f;
  if (!can[i(other)]) gain = gain + 3.0f;
  return gain >= 0.0f;
}

bool Marking::hands_over(int man, int opponent, int next) const {
  const int planned = s.men[i(man)].plan_mark;
  if ((planned < kShapeMen && t.others[i(planned)].on_pitch) || fixed[i(man)]) return false;
  const int32_t pc = his(opponent), pn = his(next);
  const bool closely = w.men[i(man)].marks_closely, next_has_ball = is_ball_man(pn), has_ball = is_ball_man(pc);
  const int mark = before[i(next)];
  if (next_has_ball) {
    if (mark == kNone && s.presses && w.frames(4.0f) < s.press_frames) return true;
    if (!outruns(man, next, opponent) && (covers_box(man, next) || !alone(man, opponent))) return true;
  } else {
    const bool stays = (m.keeps[i(man)] > 0 && m.settled_on[i(man)] == mine(man)) || has_ball || (!t.told(14, pn) && w.set_on != pn) || closely || outruns(man, next, opponent) || nearer(man, next, opponent);
    if (!stays) return true;
    if (ahead_of(t.own_lines().back, place(pn).x, 20.0f, up) && !all_forward()) return false;
  }
  const auto stays_with_him = [&] {
    const Vec3 &c = place(pc), &n = place(pn);
    const float of_c = std::fabs(math::turn(their_way(), w.kept->to_goal(pc, -up))), of_n = std::fabs(math::turn(their_way(), w.kept->to_goal(pn, -up)));
    if (of_c + (mark == man ? 10.0f : 0.0f) <= (next_has_ball ? 15.0f : 20.0f) + of_n) return true;
    const float n_side = std::fabs(n.z), c_side = std::fabs(c.z), half = t.pitch.penalty_area_half_width, inside = half - 5.0f, n_along = up * n.x, c_along = up * c.x;
    const float n_far = std::fabs(t.ball.z - n.z), c_far = std::fabs(t.ball.z - c.z);
    if (inside <= n_side || 20.0f - t.pitch.penalty_area_x <= n_along) return true;
    if (closely && c_side <= inside && (c_along + 5.0f <= n_along || c_far <= n_far)) return true;
    if (c_along - 5.0f <= n_along && (c_side <= half || c_along + 10.0f <= n_along) && (c_far <= n_far + 5.0f || (t.pitch.goal_area_half_width + 1.0f <= n_side && row(man) == 0) || c_along + 10.0f <= n_along)) return true;
    return covers_box(man, opponent);
  };
  if (!t.told(14, pc)) {
    if (!stays_with_him()) return true;
    if (nearer(man, opponent, next) && !covers_box(man, opponent) && !(has_ball && !alone(man, next))) return true;
  }
  if (outruns(man, opponent, next) && !covers_box(man, opponent)) return true;
  const int help = helper(man, opponent, false, false);
  return help != kNone && help == mark && crosses(man, next, help) && !covers_box(man, opponent);
}

bool Marking::takes_over(int from, int man, int opponent, int best) const {
  if (!hands_over(man, from, opponent)) return false;
  const int32_t pc = his(from), p = his(opponent);
  const PitchMeasures& pitch = t.pitch;
  const int32_t moment = w.frames(0.1f);
  const Vec3 then = soon(p, moment);
  const auto sensible = [&] {
    const float far = s.presses ? 20.0f : 15.0f;
    for (int n = 0; n < kShapeMen; ++n) {                     // somebody else can take care of the one whom he leaves
      const Neighbour& he = near(from, n);
      if (!is_player(he.player)) break;
      const int q = he.player % kShapeMen;
      if (role(q) == Role::none || q == man || busy(he.player)) continue;
      if (he.distance_squared > far * far) break;
      if (!(up * place(he.player).x <= up * place(pc).x + 8.0f) || fixed[i(q)] || s.men[i(q)].presses != 0) continue;
      if (owns[i(q)] == kNone) return true;
      const int32_t whom = his(owns[i(q)]);
      if (then.x * up <= soon(whom, moment).x * up && !is_ball_man(whom)) return true;
    }
    const float along = then.x * up;
    if (is_ball_man(p)) {
      if (all_forward() || s.presses) return true;
      if (7.0f - pitch.penalty_area_x > along && pitch.penalty_area_half_width > std::fabs(then.z)) return true;
      if (!w.men[i(man)].marks_closely && up * place(pc).x > t.own_lines().middle) return true;   // not times the way of the attack, as in the original
      return w.play_frames < 5 * static_cast<int32_t>(t.rate) && along > up * pitch.penalty_area_x;
    }
    if (is_ball_man(pc) || along <= up * limit_line() - 20.0f) return false;
    const Vec3 left = soon(pc, moment);
    const float his_along = left.x * up;
    if (std::fabs(t.ball.z - left.z) > std::fabs(t.ball.z - then.z) || his_along - 4.0f > along) return true;
    return sign(then.z) == sign(left.z) && his_along > along && std::fabs(left.z) > std::fabs(then.z) + 5.0f;
  };
  if (!sensible()) return false;
  if (best == kNone || best == man) return true;
  return better(man, best, opponent) && (from == opponent || !cross(place(mine(man)), place(pc), place(mine(best)), place(p)));
}

// ---- The steps.

void Marking::say_who_was_whose() {
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t whom = m.follows[i(n)];
    if (is_player(whom)) before[i(whom % kShapeMen)] = n, old[i(n)] = whom % kShapeMen;
  }
  struct Ranked {
    int opponent;
    int32_t key;
  };
  std::array<Ranked, kShapeMen> rank;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t p = his(n);
    rank[i(n)] = {n, static_cast<int32_t>(up * -1.0f * soon(p, static_cast<int32_t>(t.rate) / 6).x)};
    if (s.last_restart == Restart::throw_in && t.others[i(n)].task == Task::supports_throw) rank[i(n)].key = 10000 - static_cast<int32_t>(up) * static_cast<int32_t>(place(p).x);
  }
  game_sort(rank.data(), kShapeMen, [](const Ranked& a, const Ranked& b) { return b.key - a.key > 0; });
  for (int n = 0; n < kShapeMen; ++n) sorted[i(n)] = rank[i(n)].opponent;
  m.follows.fill(kNone);
}

void Marking::find_out_who_can() {
  for (int n = 0; n < kShapeMen; ++n) {
    const ShapeMan& he = t.men[i(n)];
    can[i(n)] = he.on_pitch && !s.men[i(n)].in_wall && !t.told(15, mine(n)) && s.men[i(n)].task != Task::guards_goal && s.men[i(n)].task != Task::in_wall && role(n) != Role::none && !busy(mine(n)) &&
                !s.men[i(n)].tied_to_restart && w.men[i(n)].kind != Task::pass_and_go;
  }
}

void Marking::give_fixed() {
  const auto fix = [&](int opponent, int man) { give(opponent, man), fixed[i(man)] = true; };
  const int32_t only = s.singled_out;
  if (is_player(only) && team_of(only) != t.side && only != s.takers[0] && only != s.takers[1]) {
    const int whom = only % kShapeMen;
    const int32_t nearest = near(whom, 0).player;
    fix(whom, before[i(whom)] != kNone ? before[i(whom)] : is_player(nearest) ? nearest % kShapeMen : 0);
  }
  // The man nearest to the ball goes at whoever has it, if he stands right or has to.
  const int32_t first = t.nearest_to_ball, with_ball = ball_man();
  if (!t.has_ball && is_player(first) && is_player(with_ball) && !(w.touch_kind == kPassTouch && (w.touch_detail == kBallInRow || w.touch_detail == kRestartTouch))) {
    const Vec3 &own = place(first), &there = place(with_ball);
    const int whom = with_ball % kShapeMen, man = first % kShapeMen;
    const MarkPlayer& he = s.players[i(first)];
    const int32_t action = w.walker(first).action;
    const bool commits = (he.next_kick >= 18 && he.next_kick <= 22) || he.next_kick == 24 || he.next_kick == 25 || runs_with_ball(action) || (action == kTraps && !he.stops_ball) ||
                         (kicks_in_play(action) && !he.plays_on) || (t.ball_height > 1.5f && !stopped_ball(w.touch_kind) && level(own, t.ball) < 5.0f);
    const bool right = w.walker(first).work != Task::waits && open_angle(own, there) == 0.0f && !stopped_ball(w.touch_kind);
    if (!busy(first) && (right || commits) && square((before[i(whom)] == man ? 2.0f : 0.0f) + 8.0f) > level_squared(there, own)) fix(whom, man);
  }
  for (int n = 0; n < kShapeMen; ++n) {
    const int planned = s.men[i(n)].plan_mark;
    if (planned >= kShapeMen || (s.last_restart == Restart::free_kick && s.men[i(n)].in_wall) || !t.others[i(planned)].on_pitch || steered(n) || is_ball_man(his(planned))) continue;
    fix(planned, n);
  }
  step_between();
}

void Marking::step_between() {
  const int32_t before_him = m.between;
  m.between = kNone;
  const int32_t with_ball = ball_man();
  if (!s.user_helps || t.in_hands || all_forward() || !is_player(with_ball) || team_of(with_ball) == t.side) return;
  const Vec3 goal{-up * t.pitch.goal.line, 0.0f, 0.0f}, &ball = t.ball;
  const float way = level_squared(goal, ball) < 1600.0f ? direction(ball, goal) : w.home_way();
  int32_t stays = before_him;
  if (is_player(stays) && (busy(stays) || !in_fan(place(stays), ball, way, 160.0f, 13.0f, 0.0f) || !steered(stays % kShapeMen))) stays = kNone;
  const Vec3 from{ball.x + up * 3.0f, ball.y, ball.z};
  const float limit = up * limit_line(), far_up = ramp(up * ball.x, limit + 10.0f, limit + 25.0f), width = far_up * 130.0f + 70.0f, reach_now = far_up * 5.0f + 10.0f;
  std::array<int32_t, kShapeMen> order;
  for (int n = 0; n < kShapeMen; ++n) order[i(n)] = mine(n);
  std::stable_sort(order.begin(), order.end(), [&](int32_t a, int32_t b) { return w.kept->squared[i(a)] < w.kept->squared[i(b)]; });
  int32_t result = stays;
  for (const int32_t p : order) {
    const int man = p % kShapeMen;
    if (!t.men[i(man)].on_pitch || !steered(man) || busy(p)) continue;
    const Vec3& here = place(p);
    const float off = angle(way, direction(ball, here)), past = level(ball, here) - (off > 20.0f ? off < 65.0f ? (off - 65.0f) / -45.0f : 0.0f : 1.0f) * 2.5f;
    if (!in_fan(here, from, way, width, reach_now, 3.0f)) {
      result = kNone;
      continue;
    }
    if (is_player(stays) && stays != result && past + 1.5f > level(ball, place(stays))) return;
    result = p;
    break;
  }
  if (!is_player(result)) return;
  give(with_ball % kShapeMen, result % kShapeMen), fixed[i(result % kShapeMen)] = true, m.between = result;
}

void Marking::measure_line() {
  line = 0.0f, line_men = 0;
  const float ahead = up * t.ball.x - up * limit_line(), spread = (ahead <= 30.0f ? std::max(0.0f, ahead) : 30.0f) / 30.0f * 6.0f + 6.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (role(n) == Role::none || row(n) != 0) continue;
    const float x = place(mine(n)).x;
    if (std::fabs(x - limit_line()) <= spread) ++line_men, line = x + line;
  }
  line = line_men != 0 ? line / static_cast<float>(line_men) : up * defence().back;
}

void Marking::list_opponents() {
  const int32_t target = is_player(t.holder) ? t.holder : is_player(t.receiver) ? t.receiver : t.other_nearest;
  const float limit = advance_limit(), half = t.pitch.penalty_area_half_width;
  const bool all = all_forward();
  for (const int n : sorted) {
    const int32_t p = his(n);
    if (left_out(n)) continue;
    const Vec3 then = plus(place(p), static_cast<float>(w.frames(0.1f)), w.expected(p));
    const bool set_on_him = t.told(14, p), had = before[i(n)] != kNone;
    const auto matters = [&] {
      if (after_corner(n)) return true;
      if (left_offside(n, then)) return false;
      float wide = g.angle, across = (half + 4.0f) + (half + 4.0f);
      if (s.frame < 15 * static_cast<int32_t>(t.rate) && t.instructions[4] != 1) wide = wide + g.angle_at_start;
      const float more = had ? 1.0f : 0.0f;
      if (had) wide = wide + g.angle_kept, across = across + static_cast<float>(g.side_kept);
      const float back = std::fabs(limit_line() - then.x);
      if (static_cast<float>(g.at_line) > back && s.deep_wing) across = across + static_cast<float>(g.side_deep);
      if (!(back <= static_cast<float>(g.near_line))) {
        if (!(all || set_on_him || is_ball_man(p) || up * then.x <= (had ? static_cast<float>(g.ahead_kept) + limit : limit))) return false;
        if (!(set_on_him || t.attack_level >= 3 || p == target || back <= static_cast<float>(g.near_line_any_way) ||
              angle(w.kept->goal(-up).ball_way, direction(t.ball, then)) <= danger(n) * 50.0f + wide)) return false;
      }
      if (is_player(target) && p != target) {
        const Vec3& his_place = place(target);
        const bool hidden = danger(n) < (had ? 0.7f : 1.0f) && !(more + 10.0f > level(his_place, then)) && !set_on_him;
        if (t.attack_level < 3 && hidden && std::fabs(line - then.x) > more + 8.0f &&
            std::fabs(math::turn(w.on_pitch(target).facing, then.z == his_place.z && then.x == his_place.x ? 0.0f : direction(his_place, then))) > (had ? 10.0f : 0.0f) + 135.0f) return false;
      }
      return std::fabs(then.z - t.ball.z) <= across || set_on_him || (more + half > std::fabs(then.z) && -up * then.x > t.pitch.penalty_area_x - 5.0f - more);
    };
    if (matters()) list[i(listed++)] = n;
  }
}

void Marking::give_chosen() {
  for (int n = 0; n < kShapeMen; ++n) {
    if (!s.men[i(n)].chosen) continue;
    int whom = kNone;
    if (w.walker(mine(n)).work == Task::marks) whom = old[i(n)] != kNone ? old[i(n)] : 0;
    else
      for (const Neighbour& he : w.pitch->near[i(mine(n))][i(1 - t.side)])
        if (is_player(he.player) && t.others[i(he.player % kShapeMen)].on_pitch && he.player != s.takers[0] && he.player != s.takers[1]) {
          whom = he.player % kShapeMen;
          break;
        }
    if (whom == kNone) continue;
    give(whom, n), std::replace(list.begin(), list.end(), whom, kNone);
  }
}

void Marking::keep() {
  // Just now the ball is on its way or comes from a kick: whoever has somebody stays with him.
  int32_t with_ball = ball_man();
  if (!is_player(with_ball) && touched_by_kick(w.touch_kind) && s.touch_side != t.side) with_ball = s.touched_by;
  bool now = is_player(with_ball) && (ball_is_sent() || w.walker(with_ball).action == 8);
  if (touched_by_kick(w.touch_kind))
    now = now || (t.ball_height > 1.0f && w.touch_kind == kPassTouch && (s.touch_64 == 3 || s.touch_64 == 4)) || (w.touch_detail == 4 && w.touch_kind == kPassTouch) || (w.touch_detail == 3 && w.touch_kind == 1) ||
          s.frame < s.touch_frame + 3;
  const float box = 4.0f - t.pitch.penalty_area_x, half = t.pitch.penalty_area_half_width;
  const bool clear = w.touch_kind == kPassTouch && w.touch_detail == 5 && ((box > up * t.real_ball.x && half > std::fabs(t.real_ball.z)) || (up * t.ball.x <= box && std::fabs(t.ball.z) <= half));
  const int32_t first = t.nearest_to_ball;
  for (int n = 0; n < listed; ++n) {
    const int whom = list[i(n)];
    if (whom == kNone || before[i(whom)] == kNone || owner[i(whom)] != kNone) continue;
    const int32_t p = his(whom);
    const int man = before[i(whom)];
    if (s.men[i(man)].left_out) continue;
    const auto stays = [&] { give(whom, man), list[i(n)] = kNone; };
    if (after_corner(whom)) {
      stays();
      continue;
    }
    if (now || clear) {
      stays(), can[i(man)] = false;
      continue;
    }
    const bool at_ball = is_ball_man(p);
    if (w.runs_free && at_ball) {
      stays();
      continue;
    }
    if (!can[i(man)] || (first == mine(man) && !at_ball) || owns[i(man)] != kNone || pressing(man, at_ball)) continue;
    const int planned = s.men[i(man)].plan_mark;
    const Vec3 &own = place(mine(man)), &there = place(p);
    // The original compares the number of the opponent whom the plan names with that of the man himself.
    if ((planned == man && !at_ball && t.others[i(planned)].on_pitch && !steered(man)) || m.keeps[i(man)] != 0) {
      stays();
      continue;
    }
    const int help = helper(man, whom, false, false);
    if (s.set_piece && half > std::fabs(there.z) && -up * there.x > t.pitch.penalty_area_x - 5.0f) {
      stays();
      continue;
    }
    const float holds = at_ball && s.men[i(man)].has_style_10 ? g.user_keeps_ball_man : g.user_keeps;
    if (steered(man) && open_angle(own, there) != 0.0f && level_squared(there, own) > holds * holds) {
      candidate[i(n)] = man;
      continue;
    }
    if (!may_follow(whom, man, false)) continue;
    const float far = radius(whom);
    bool gives_up = false;
    for (int k = 0; k < kShapeMen && !gives_up; ++k) {
      const Neighbour& he = near(whom, k);
      if (!is_player(he.player) || he.player == mine(man) || (he.player == first && !at_ball)) continue;
      const int q = he.player % kShapeMen;
      if (!t.men[i(q)].on_pitch || !can[i(q)]) continue;
      if (he.distance_squared >= far * far) break;
      if (s.men[i(q)].presses != 0 && (s.men[i(man)].presses != 5 || !at_ball)) continue;   // it asks for the press of the man who has him, as the original does
      const int32_t task = s.men[i(q)].task;
      if (((task == Task::presses || task == Task::delays) && !at_ball) || !may_follow(whom, q, false)) continue;
      const bool over = owns[i(q)] == kNone || hands_over(q, owns[i(q)], whom);
      gives_up = over && ((help == q && crosses(man, whom, help)) || !better(man, q, whom));
    }
    if (gives_up) candidate[i(n)] = man;
    else stays();
  }
}

void Marking::find() {
  const int32_t first = t.nearest_to_ball;
  for (int n = 0; n < listed; ++n) {
    const int whom = list[i(n)];
    if (whom == kNone || owner[i(whom)] != kNone) continue;
    const int32_t p = his(whom);
    int best = std::exchange(candidate[i(n)], kNone);
    const bool single = p == s.singled_out, at_ball = is_ball_man(p);
    bool taken = false;
    for (int k = 0; k < kShapeMen; ++k) {
      const Neighbour& he = near(whom, k);
      if (!is_player(he.player) || (he.player == first && !at_ball)) continue;
      const int q = he.player % kShapeMen;
      if (!can[i(q)] || pressing(q, at_ball) || !t.men[i(q)].on_pitch || (t.has_ball && owns[i(q)] != kNone) || s.men[i(q)].left_out) continue;
      const int32_t his_row = row(q);
      if (s.last_restart == Restart::goal_kick && t.restart_kind == 0 && his_row != 2 && ahead_of(shape.places[i(q)].x, place(p).x, 7.0f, up)) continue;
      float far = radius(whom);
      if (his_row == 2 && t.since_kick_off < static_cast<uint32_t>(7 * static_cast<int32_t>(t.rate)) && k == 0) far = far + 20.0f;
      if (alone(kNone, whom)) far = far + 20.0f;
      const bool begins = t.since_kick_off < static_cast<uint32_t>(w.frames(3.0f));
      if (at_ball && k < 3) far = far + 20.0f;
      else if (begins) far = far + 5.0f;
      if (he.distance_squared > far * far) break;
      if (!allowed(whom, q)) {
        if (q == best) best = kNone;
        continue;
      }
      const int has = owns[i(q)];
      if (has != kNone) {
        if (m.keeps[i(q)] != 0 || !takes_over(has, q, whom, best)) {
          if (q == best) best = kNone;
          continue;
        }
        taken = true;
      }
      if (const int help = helper(q, whom, true, single); help != kNone && best != kNone && !better(q, q == best ? help : best, whom)) continue;
      if (!may_follow(whom, q, single)) {
        if (at_ball && he.player != first && shape.home_rows[i(q)] != 0 && shape.screening != he.player) continue;
        if (q == best) best = kNone;
        if (owns[i(q)] == kNone || !is_ball_man(his(owns[i(q)]))) continue;
      }
      if (!(he.distance_squared <= 0.48999998f) && open_angle(place(he.player), place(p)) != 0.0f && q != best) {
        if (best != kNone ? !better(q, best, whom) : !(taken || has == kNone || (can[i(q)] && owns[i(q)] == kNone))) continue;
        best = q;
      }
      if (taken) {
        if (best == kNone || (q != best && better(q, best, whom))) best = q;
      } else if (can[i(q)] && owns[i(q)] == kNone && best != q) {
        if (best != kNone) {
          if (better(q, best, whom)) best = q;
        } else if (!begins || his_row != 2) {
          give(whom, q);
          break;
        } else best = q;
      }
    }
    if (owner[i(whom)] != kNone || best == kNone || (!taken && !at_ball && (!can[i(best)] || owns[i(best)] != kNone))) continue;
    if (const int leaves = owns[i(best)]; leaves != kNone) {
      // Whom he leaves comes next.
      list[i(n)] = leaves, candidate[i(n)] = kNone, owns[i(best)] = kNone, owner[i(leaves)] = kNone;
      m.keeps[i(best)] = w.frames(0.1f), m.settled_on[i(best)] = mine(best), --n;
    }
    give(whom, best);
  }
}

void Marking::settle() {
  uint32_t waits = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    const int whom = owns[i(n)];
    if (whom == kNone) continue;
    const float known = s.leader_knows >= 0 ? static_cast<float>((s.men[i(n)].knows_plan + s.leader_knows) >> 1) : 99.0f;
    if (!(known > 50.0f) && (before[i(whom)] != kNone ? before[i(whom)] : 0) != n) {
      const int32_t wait = static_cast<int32_t>(ramp_down(known, 10.0f, 50.0f) * 60.0f);
      const bool begins = m.changes_to[i(n)] != whom;
      if (begins) m.changes_to[i(n)] = whom, m.changes_since[i(n)] = s.frame;
      if (begins || static_cast<int32_t>(std::fabs(static_cast<float>(s.frame - m.changes_since[i(n)]))) <= wait) {
        waits |= 1u << n;
        continue;
      }
    }
    m.follows[i(n)] = his(whom);
  }
  for (int n = 0; n < kShapeMen; ++n)
    if ((waits >> n & 1) == 0) m.changes_to[i(n)] = kNone, m.changes_since[i(n)] = 0;
}

bool marks_at_all(const MarkSight& s) { return !s.stopped; }

void order_markers(const MarkSight& s, const MarkMemory& m, TeamOrders& orders) {
  const auto was_marking = [&](size_t n) { const int32_t task = s.around->team->men[n].task; return task == Task::marks || task == Task::to_ball; };
  for (size_t n = 0; n < orders.size(); ++n) {
    ManOrders& his = orders[n];
    if (!marks_at_all(s) || s.has_ball) {
      if (was_marking(n)) his.clear(s.frame);
    } else if (m.follows[n] != kNobodyInShape) {
      if (outranks(Task::marks, his.task, s.around->men[n])) his.give(Task::marks, s.frame);
    } else if (was_marking(n)) {
      if (his.next_task == Task::covers) his.give(Task::covers, s.frame), his.place = his.next_place;
      else if (his.task != Task::guards_goal) his.clear(s.frame);
    }
  }
}

void assign_marks(const MarkSight& s, MarkMemory& m) {
  const bool had_ball = s.around->team->has_ball;
  for (size_t n = 0; n < kShapeMen; ++n) {
    if (!had_ball && m.keeps[n] > 0) --m.keeps[n];
    else {
      if (had_ball) m.keeps[n] = 0;
      m.settled_on[n] = kNobodyInShape;
    }
  }
  if (!marks_at_all(s) || s.has_ball) {
    m.follows.fill(kNobodyInShape);
    return;
  }
  Marking marking(s, m);
  marking.say_who_was_whose(), marking.find_out_who_can(), marking.give_fixed(), marking.measure_line(), marking.list_opponents();
  marking.give_chosen(), marking.keep(), marking.find(), marking.settle();
}

}  // namespace pes::match
