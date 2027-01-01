#include "match/press.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "match/action_groups.h"
#include "match/closer_sight.h"
#include "match/closing_in.h"
#include "match/pitch_math.h"
#include "match/player_frame.h"
#include "match/walk_to_place.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_down;
using math::ramp_up;
using math::turn;

// A man whom nobody steers knows what his team knows.
struct Mate {
  const CloserSight& sight;
  int man;
  int32_t whom;                              // he presses, 0 to 21; 255: nobody
  const PressSituation* by_ball;             // as his own, but with the one of the others who is at the ball; null: nobody is

  int32_t player() const { return sight.team().player(man); }
  bool goes_round() const { return std::ranges::find(sight.defenders->round_ball, player()) != sight.defenders->round_ball.end(); }   // one of those who close the sides round the ball
};

struct Search : ClosingIn {
  const Mate* mate = nullptr;                // null: a user steers him
  bool alone() const { return mate && !is_player(mate->whom); }   // there is nobody whom he could press: `other` is empty

  Vec3 target(PressMemory& memory) const;
  bool runs_along(const Vec3& target) const;
  bool closes(const Vec3& target, float way, bool before) const;
  void decide(PressRun& run, bool closing, bool along) const;
  int32_t pace_for(const Vec3& target, float far, float way, int32_t action, bool beside_ball) const;   // for a user
  int32_t style(const Vec3& target) const;
};

// 0x140962440
Vec3 Search::target(PressMemory& memory) const {
  const bool keeper_claims = mate && mate->sight.keeper_claims && mate->player() == mate->sight.around().keeper;
  Vec3 out = keeper_claims && !s.owned ? s.meets_ball : where_ball_goes();
  if (s.just_touched) {
    if (memory.on) return memory.target;
    memory.target = place;
    go(memory.target, direction(place, out), 5.0f);
    return out;
  }
  memory.side = [&] {
    if (alone()) return 0.0f;
    if (mate && mate->sight.around().set_on == mate->whom && level_squared(ball(), s.next_play) > level_squared(ball(), s.meets_ball)) return out = s.meets_ball, 0.0f;
    if (level(his, s.next_play) > level(place, s.next_play) + 0.5f) return 0.0f;
    if (!mate) return beside(out, memory.side, false);
    return mate->by_ball ? ClosingIn{*mate->by_ball}.beside(out, memory.side, false) : 0.0f;
  }();
  return memory.target = out;
}

// He runs beside the opponent, who takes the ball back towards his own goal, to the same place. 0x140962AF0
bool Search::runs_along(const Vec3& target) const {
  if (!s.owned) return false;
  const float way = direction(place, target);
  if (std::fabs(turn(s.to_goal, way)) >= 50.0f || std::fabs(turn(other.facing, own.facing)) >= 60.0f) return false;
  const Vec3 seen = math::turned(his - place, -way);
  if (!(seen.x > -1.5f && seen.x < 1.5f && seen.z > 0.0f && seen.z < level(place, target))) return false;
  return level_squared(ball(), target) <= 42.25f && std::fabs(turn(direction(place, his), direction(his, target))) <= 30.0f;
}

// Whether he may sprint at the opponent; a calm player does not when that one faces him from near.
bool Search::closes(const Vec3& target, float way, bool before) const {
  if (alone()) return true;
  const float calm = ramp_down(static_cast<float>(s.aggression), 60.0f, 95.0f), soon = static_cast<float>(static_cast<uint32_t>(s.rate * 0.1f + 0.5f));
  const Vec3 his_soon = plus(his, soon, other.step);
  const float more = before ? 0.5f : 0.0f;
  return !(calm * 7.0f > more + level(plus(place, soon, own.step), his_soon) && calm * 1.5f + 1.0f > more + level(target, his_soon) && angle(other.facing, way) > (before ? 5.0f : 0.0f) + 130.0f);
}

int32_t Search::pace_for(const Vec3& target, float far, float way, int32_t action, bool beside_ball) const {
  const float own_goal = -side() * s.pitch.goal.line;
  if (s.pitch.goal.line - s.pitch.penalty_area_x > square(target.x - own_goal) + square(target.z)) return 4;   // metres against their square, as in the original
  if (80.0f > angle(math::direction_degrees(s.ball.velocity), way) || (!alone() && 50.0f > angle(other.facing, way))) return far > 1.5f ? 4 : (far > 1.0f) + 2;
  if (beside_ball && level_squared(target, s.way_end) <= 1.44f) return 2;
  if (action == 3) return beside_ball && own.gait == 2 ? 1 : (far > 1.0f) + 2;
  // Close to the ball, and the other one is at it: he goes on as fast as he was told to before. 0x140962010
  if (!alone() && at_the_ball(other.action) && own.work == kPress && s.from_ball < 2.0f) return own.pace;
  const float expected = std::sqrt(square(own.expected.x) + square(own.expected.z));
  const int32_t pace = kmh_from(expected, s.rate) > 14.0f && std::fabs(turn(way, own.way)) < 12.0f ? 4 : (far > 3.5f) + 3;
  if (s.bends_to) way = direction(place, *s.bends_to);
  // Nobody has the ball, and the opponent stands between him and it.
  const float to_him = direction(place, his);
  if (!s.owned && !alone() && std::fabs(turn(way, to_him)) < 30.0f && std::fabs(turn(to_him, s.other_to_ball)) < 25.0f) return 4;
  return pace;
}

// 0x1409636D0
void Search::decide(PressRun& run, bool closing, bool along) const {
  const float far = level(place, run.target), way = direction(place, run.target);
  const bool with_ball = !alone() && other.action >= 4 && other.action <= 7, given = s.constants.given;
  const float aside = std::fabs(turn(s.to_ball, way));
  const bool beside_ball = s.with_opponent && far < 3.5f && aside > 60.0f && aside < 110.0f;
  if (beside_ball || (angle(way, s.ball_way) > 30.0f && !(with_ball && 95.0f > angle(way, other.action_way)) && 60.0f > angle(own.facing, way) && s.constants.near > far)) run.action = 3;

  const bool is_there = level_squared(place, run.target) < 2.25f, slows = given && !mate;   // without the button to sprint
  const bool sprints = closing && far > 2.0f && (s.sprints || !slows);
  run.pace = sprints ? 4 : (far > 1.0f) + 2;
  if (sprints || !closing || !(is_there || slows)) return;
  run.pace = is_there ? std::max(2, own.pace) : pace_for(run.target, far, way, run.action, beside_ball);
  run.pace = std::min(run.pace, 0.8f > far ? 1 : 1.2f > far ? 2 : 1.5f > far ? 3 : 4);
  if (mate && is_tired(mate->sight, mate->man)) run.action = 2;
  const bool minds_him = !mate || mate->goes_round() || mate->sight.team().men[static_cast<size_t>(mate->man)].task != kPress;
  if (minds_him && !alone() && along && other.pace != 0 && 2.0f > level(place, his)) run.pace = std::min(run.pace, other.pace);
}

// 0x140962250
int32_t Search::style(const Vec3& target) const {
  const float squared = level_squared(place, target);
  if (squared >= 144.0f) return 2;
  if (mate && is_tired(mate->sight, mate->man)) return 1;
  if (squared <= 25.0f) return 0;
  if (!mate || square(s.constants.near) < squared) return 1;
  const WalkSight& w = mate->sight.around();
  const float way = direction(place, next_on_way(w.walker(mate->player())));
  return (angle(own.facing, w.kept->to_ball(mate->player())) >= 10.0f || std::fabs(turn(way, own.facing)) >= 15.0f) && angle(s.to_goal, way) >= 45.0f;
}

// Whoever of the others is in an action at the ball and has not touched it yet. 0x140962100
int32_t about_to_touch(const CloserSight& c) {
  const int32_t first = c.team().side == 0 ? kShapeMen : 0;
  for (int32_t p = first; p < first + kShapeMen; ++p) {
    const MarkPlayer& he = c.marks().players[static_cast<size_t>(p)];
    if (c.around().on_pitch(p).takes_part && at_the_ball(c.around().walker(p).action) && he.touch != 0 && he.touch > he.played) return p;
  }
  return kNobodyInShape;
}

constexpr std::array<float, 5> kKmh{0.0f, 5.0f, 11.0f, 16.0f, 28.0f};
}  // namespace

PressConstants decode_press_constants(std::span<const uint8_t> section) {
  PressConstants c;
  if (section.size() < 44) return c;
  c.given = section[36] != 0;
  if (c.given) std::memcpy(&c.near, section.data() + 40, sizeof(float));
  return c;
}

PressRun press(const PressSituation& s, PressMemory& memory) {
  if (!memory.on) memory = {};
  const Search search{{s}};
  PressRun run{.target = search.target(memory)};
  memory.on = true;
  memory.closes = search.closes(run.target, direction(s.own.place, run.target), memory.closes != 0);
  search.decide(run, memory.closes != 0, search.runs_along(run.target));
  run.kmh = kKmh[static_cast<size_t>(run.pace)];
  run.style = search.style(run.target);
  return run;
}

PressOrder press(const CloserSight& c, int man, TeamPressMemory& memory) {
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  const int32_t me = t.player(man), whom = whom_to_close(c), at_ball = is_player(t.holder) ? t.holder : t.other_nearest;
  const auto with = [&](int32_t other) { return closing_situation(c, man, is_player(other) ? other : me); };
  if (!memory.press.on) memory = {};

  const PressSituation his = with(whom), by_ball = with(at_ball);
  const Mate goes{c, man, whom, is_player(at_ball) ? &by_ball : nullptr};
  const Search way{{his}, &goes};
  PressOrder order{.run = {.target = way.target(memory.press), .pace = 3}};
  const Vec3 &own = w.place(me), &target = order.run.target;
  memory.press.on = true;

  std::optional<Vec3> corner = corner_on_way_back(w, man, target);
  if (!corner && !c.helped(2)) {
    corner = corner_for_presser(c, man, target);
    if (!corner && has_open_way(w, c.defenders->ball_in_tenth)) corner = corner_to_meet(c, man, target);
    order.bends = corner.has_value();
  }
  if (corner) {
    order.corner = {own, *corner, target}, order.corners = 3;
  } else {
    memory.runs_along = !way.alone() && way.runs_along(target);
    if (own.x != target.x && own.z != target.z) order.corner = {own, {target.x, 0.0f, target.z}}, order.corners = 2;
  }

  const int32_t him = is_player(whom) ? whom : about_to_touch(c);
  const PressSituation near_him = with(him);
  const Mate meets{c, man, him, nullptr};
  const Search manner{{near_him}, &meets};
  memory.press.closes = manner.closes(target, direction(own, target), memory.press.closes != 0);
  manner.decide(order.run, memory.press.closes != 0, memory.runs_along != 0);
  order.run.kmh = kKmh[static_cast<size_t>(order.run.pace)];
  order.looks_at = meets.goes_round() ? t.ball : looks_without_ball(c, man);
  order.run.style = manner.style(target);
  return order;
}

}  // namespace pes::match
