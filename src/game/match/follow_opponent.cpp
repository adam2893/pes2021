#include "match/follow_opponent.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/marking_rules.h"
#include "match/match_board.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/shape_helpers.h"
#include "match/walk_to_place.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using forming::ahead_of;
using forming::sign;
using math::ramp_down;
using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

namespace {
constexpr int32_t kRuns = 2, kWatches = 3, kSprint = 4;                      // kinds of action; a pace
constexpr int32_t kCovers = 50, kComesShort = 43, kToBall = 58;             // tasks; the second name is a guess
constexpr int32_t kKeepsBall = 7, kHoldsShape = 1;                          // kinds of work
constexpr int32_t kNoStyle = 8;
constexpr size_t i(int32_t n) { return static_cast<size_t>(n); }

float off(float a, float b) { return std::fabs(turn(a, b)); }
float metres_of(const Vec3& v) { return std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z); }

// 1 beside the penalty area, from eight metres before it to the goal line, and less in the eight metres round that. 0x140A72FB0 with 12
float wing_share(const PitchMeasures& pitch, const Vec3& place) {
  constexpr float kEdge = 8.0f;
  const float x = std::fabs(place.x), z = std::fabs(place.z), from = pitch.penalty_area_x - 8.0f, to = pitch.goal.line, inside = pitch.penalty_area_half_width, outside = pitch.half_width;
  if (x > from && to > x && z > inside && outside > z) return 1.0f;
  if (!(x > from - kEdge && to + kEdge > x && z > inside - kEdge && outside + kEdge > z)) return 0.0f;
  if (z < inside) return (z - (inside - kEdge)) / (inside - (inside - kEdge));
  if (z > outside) return (z - (outside + kEdge)) / (outside - (outside + kEdge));
  if (from > x) return (x - (from - kEdge)) / (from - (from - kEdge));
  if (to < x) return (x - (to + kEdge)) / (to - (to + kEdge));
  return 1.0f;
}

struct Following {
  const CloserSight& c;
  const DefenderSight& d;
  const MarkSight& marks;
  const WalkSight& w;
  const ShapeSight& t;
  const int man;
  const int32_t me, whom;                    // whom: 255 for nobody
  const float up;
  const Vec3 &own, &ball;                    // ball: where everybody expects it
  const MarkerMemory& mine;
  const WalkMan& told;
  const float attack, home;                  // the directions in which his team attacks and defends

  Following(const CloserSight& sight, int m)
      : c(sight), d(*sight.defenders), marks(sight.marks()), w(sight.around()), t(sight.team()), man(m), me(t.player(m)), whom(t.men[i(m)].follows), up(t.up), own(w.place(me)), ball(t.ball),
        mine((*d.markers)[i(m)]), told(w.men[i(m)]), attack(w.up_way()), home(w.home_way()) {}

  bool has_whom() const { return is_player(whom); }
  const Vec3& his() const { return w.place(whom); }
  Vec3 soon(int32_t p) const { return plus(w.place(p), static_cast<float>(w.frames(0.1f)), w.on_pitch(p).velocity); }
  bool all_forward() const { return t.told(13); }
  bool set_on_him() const { return t.told(14, whom); }
  // Who of his team is the second from its own goal line.
  bool is_second_last() const { return t.men[i(man)].rank_from_line == 1; }
  // And how far the next one is from the offside line then, if the first of the two is not beyond it.
  std::optional<float> next_from_line(bool soon_there) const {
    const float line = t.own_lines().offside;
    if (!is_second_last() || !(up * line >= up * own.x)) return {};
    for (int n = 0; n < kShapeMen; ++n)
      if (t.men[i(n)].rank_from_line == 2) return std::fabs(line - (soon_there ? soon(t.player(n)).x : w.place(t.player(n)).x));
    return {};
  }

  // How much he gives up of his place for the one where he would cover somebody else: across the pitch, and along it.
  float gives_aside() const;                 // 0x14062BA80, 0x14062C170, 0x14062C280
  std::pair<float, float> gives(const Vec3& place) const;   // 0x14062BE30
  Vec3 place() const;                        // 0x14062BF40, 0x14062B6C0
  bool covers() const;                       // 0x14096D780
  bool heads_off(const Vec3& target, int32_t action) const;   // 0x142106AB0
  void lay_way(CloserOrder& order) const;
  std::optional<Vec3> corner_on_pass(const Vec3& target) const;     // 0x14096CE40
  bool keeps_up(const Vec3& target, int32_t pace) const;            // 0x14096D2D0
  void choose_manner(CloserOrder& order, RunTimes& times) const;
  Vec3 looks(const CloserOrder& order) const;
  Vec3 looks_ahead(const CloserOrder& order) const;                 // 0x14095CFC0
  int32_t style(const CloserOrder& order) const;
  int32_t plain_style(const CloserOrder& order) const;              // 0x140956A20, 0x14095FD90
  int32_t covering_style(const CloserOrder& order) const;           // 0x1409C7EF0
};

float Following::gives_aside() const {
  if (!has_whom()) return 0.0f;
  const PitchMeasures& pitch = t.pitch;
  const Vec3& he = his();
  const float back = t.own_lines().back;
  float share = 0.0f;
  if (!ahead_of(he.x, ball.x, 2.0f, up)) share = 0.7f;
  else if (!ahead_of(he.x, ball.x, 10.0f, up)) share = ramp_down(std::fabs(ball.x - he.x), 2.0f, 10.0f) * 0.7f;
  const float deep = ahead_of(back, he.x, 0.0f, up) ? ramp_down(std::fabs(back - he.x), 2.0f, 12.0f) : 1.0f;
  const float before = pitch.goal_area_half_width + 5.0f > std::fabs(ball.z) && ahead_of(back, ball.x, 0.0f, up) ? ramp_up(std::fabs(back - ball.x), 4.0f, 12.0f) : 0.0f;
  share -= deep * 0.4f * before;
  if (w.seat(Phase::defending, man).row == 0 && w.shape().roles[i(man)] == Role::centre_back && !outermost_of_row(t, w.shape(), man, true))
    share *= 1.0f - ramp_up(std::fabs(ball.z), pitch.penalty_area_half_width - 1.0f, pitch.penalty_area_half_width + 7.0f) * 0.8f;
  share = std::fmax(0.0f, share);
  if (c.ball_deep && std::fabs(t.real_ball.z) <= 10.0f && pitch.penalty_area_half_width <= std::fabs(he.z)) share += 0.3f;
  if (std::fabs(he.z) <= pitch.penalty_area_half_width - 6.0f && pitch.penalty_area_x - 14.0f <= up * he.x * -1.0f && ball.x * up <= 0.0f)
    if (const float wing = wing_share(pitch, ball); wing > 0.0f && 1.0f - wing <= share) share = 1.0f - wing;
  return share;
}

std::pair<float, float> Following::gives(const Vec3& place) const {
  const float aside = gives_aside(), next = c.next_places[i(man)].x;
  if (ahead_of(place.x, next, 0.0f, up)) return {aside, 0.0f};
  const float along = ahead_of(place.x, ball.x, 1.0f, up) ? ramp_down(std::fabs(ball.x - place.x), 1.0f, 3.0f) : 1.0f;
  return {aside, aside > along ? aside : along};
}

Vec3 Following::place() const {
  Vec3 target = told.told;
  if (told.kind == 36 || told.kind == kComesShort || d.level / 100 < 2 || t.men[i(man)].next_task != kCovers || !has_whom()) return target;
  auto [aside, along] = gives(target);
  if (t.instructions[5] == 1 && c.closed_side <= 1) {   // 0x14062B4C0
    if (const auto first = std::ranges::find(t.men, kToBall, &ShapeMan::task); first != t.men.end()) {
      const Vec3& there = w.place(t.player(static_cast<int>(first - t.men.begin())));
      const float side = (c.closed_side != 0) == (up > 0.0f) ? 0.0f : 180.0f;
      if (angle(direction(ball, there), side) <= 105.0f) {
        const float share = ramp_up(level(there, ball), 7.0f, 15.0f);
        aside = share * aside, along = share * along;
      }
    }
  }
  if (!(aside > 0.0f || along > 0.0f)) return target;
  float x = along * 100.0f, z = aside * 100.0f;
  if (set_on_him() || all_forward()) x = z = 0.0f;
  const float line = up * t.own_lines().offside, keeps = (mine.alone ? ramp_down(level(his(), own), 5.0f, 10.0f) : ramp_up(up * ball.x, line + 10.0f, line + 20.0f)) * 100.0f;
  x += (0.0f - x) * keeps / 100.0f, z += (0.0f - z) * keeps / 100.0f;
  const float far = ramp_up(up * his().x - up * own.x, 6.0f, 15.0f) * 100.0f;
  const Vec3& next = c.next_places[i(man)];
  target.x = (next.x - target.x) * (x + (100.0f - x) * far / 100.0f) / 100.0f + target.x;
  target.z = (next.z - target.z) * (z + (100.0f - z) * far / 100.0f) / 100.0f + target.z;
  return target;
}

bool Following::covers() const {
  if (t.in_hands) return false;
  const auto [aside, along] = gives(told.told);
  return aside > 0.5f || along > 0.5f || up * t.own_lines().offside > up * ball.x - 5.0f;
}

// He is before the last line and goes back for a high ball that nobody has yet.
bool Following::heads_off(const Vec3& target, int32_t action) const {
  if (is_player(t.holder) || ahead_of(t.own_lines().back, own.x, 7.0f, up) || ahead_of(ball.x, own.x, 2.0f, up) || level_squared(own, ball) > 400.0f || c.path->point(0).position.y < 1.8f) return false;
  if (angle(home, math::direction_degrees(t.ball_velocity)) > 75.0f) return false;
  return !(metres_of(w.expected(me)) > w.metres_at(22.5f) * 0.7f && w.walker(me).pace >= 3 && action == kRuns && angle(home, direction(own, target)) < 55.0f);
}

std::optional<Vec3> Following::corner_on_pass(const Vec3& target) const {
  if (up * own.x + 3.0f > up * target.x || mine.cuts_off || !has_whom() || std::fabs(target.z - his().z) > 3.0f) return {};
  if (const std::optional<float> next = next_from_line(false); next && *next > 2.0f) return {};
  if (std::fabs(target.x - own.x) / std::fabs(target.z - own.z) < 0.6666666f || (own.x == target.x && own.z == target.z)) return {};
  Vec3 end = his();
  go(end, direction(his(), target), 50.0f);
  const std::optional<Vec3> foot = foot_on(his(), end, own);
  if (!foot || (foot->x == own.x && foot->y == own.y && foot->z == own.z) || foot->x == target.x || foot->z == target.z || level(own, *foot) < 4.0f) return {};
  const Vec3 corner{(target.x + target.x + foot->x) / 3.0f, 0.0f, (target.z + target.z + foot->z) / 3.0f};
  return own.x == corner.x || own.z == corner.z || corner.x == target.x || corner.z == target.z ? std::nullopt : std::optional(corner);
}

void Following::lay_way(CloserOrder& order) const {
  const Vec3& target = order.target;
  if (own.x == target.x || own.z == target.z) return;
  const auto by = [&](const std::optional<Vec3>& corner) {
    if (corner) order.corner = {own, *corner, target}, order.corners = 3;
    return corner.has_value();
  };
  if (by(corner_back_first(w, man, target)) || by(corner_on_way_back(w, man, target))) return;
  const bool closes = is_player(c.shuts_out[i(man)]) && !set_on_him() && whom != w.set_on;
  order.bends = (closes && by(corner_for_presser(c, man, target))) || by(corner_on_pass(target));
  if (!order.bends) order.corner = {own, target}, order.corners = 2;
}

// The opponent is faster than his own pace would be, and he must not let him go.
bool Following::keeps_up(const Vec3& target, int32_t pace) const {
  const Walker& he = w.walker(whom);
  if (c.players[i(whom)].flag_3) return false;
  if (!(w.metres_at(32.7f) * 0.4f <= metres_of(w.expected(whom))) && !((marks.last_restart == 4 || marks.last_restart == 5) && he.pace >= 4)) return false;
  const int32_t as = he.action == kWatches ? std::min(he.pace, 3) : he.pace, gait = w.on_pitch(whom).gait;
  if (as <= pace || as <= 2 || (he.action != 0 && he.action != kRuns && he.action != kWatches) || gait < 2 || gait > 4) return false;
  const float goes = w.moves_to(whom), way = direction(own, target), then = up * soon(whom).x;
  if (off(goes, way) > 65.0f) return false;
  if (angle(home, goes) < 85.0f && angle(way, home) < 85.0f) {
    const float faster = ramp_up(static_cast<float>(c.players[i(whom)].speed - c.players[i(me)].speed), 0.0f, 20.0f);
    if (faster + faster + 5.0f > then - up * own.x) return true;
  }
  return up * t.own_lines().offside + 5.0f > then && std::fabs(own.z - target.z) > 3.0f;
}

void Following::choose_manner(CloserOrder& order, RunTimes& times) const {
  const Vec3& target = order.target;
  int32_t& pace = order.pace;
  const auto at_least = [&](int32_t v) { pace = std::max(pace, v); };
  if (!has_whom()) {                         // 0x14096CC90, 0x14096C3D0
    pace = 2, order.action = kRuns;
    return;
  }
  const PitchMeasures& pitch = t.pitch;
  const int32_t kept = holding_pace(w, man, target, times);
  pace = kept, order.action = kept < 3 ? kWatches : kRuns;
  const float way = direction(own, target);
  if (off(direction(own, told.looks_at), way) < 35.0f && off(way, attack) > 145.0f && ahead_of(ball.x, own.x, 0.0f, up)) order.action = kRuns;

  const Walker& he = w.walker(whom);
  const Vec3 &now = his(), then = soon(whom), here = soon(me);
  const int32_t as = he.pace;
  const bool comes = as <= 3 && (he.action == kWatches || he.action == 72) && t.others[i(whom % kShapeMen)].task == kComesShort && off(attack, w.on_pitch(whom).facing) < 65.0f;
  if (!comes && keeps_up(target, pace)) pace = as;
  const float goes = w.moves_to(whom);
  const bool turns_off = off(goes, way) > 65.0f && as >= 3;
  const int32_t with_ball = is_player(t.holder) ? t.holder : t.other_nearest;
  const bool kicking = is_player(with_ball) && ((sends_ball(w.walker(with_ball).action) && marks.players[i(with_ball)].played < marks.players[i(with_ball)].touch) || w.walker(with_ball).work == kKeepsBall);
  const float line = up * t.own_lines().offside, goal = up * target.x, along = up * here.x, his_along = up * then.x, box = pitch.penalty_area_x;

  if (pace < kSprint) {
    const float faster = ramp_up(static_cast<float>(c.players[i(whom)].speed - c.players[i(me)].speed), 0.0f, 20.0f);
    if (as == kSprint && off(direction(here, target), home) < 90.0f) {
      float share = ramp_up(along, -box, 10.0f - box);
      if (const std::optional<float> next = next_from_line(true)) share = std::fmin(ramp_down(*next, 1.0f, 2.0f), share);
      const float room = share + share + 1.5f + share * faster + (kicking ? 1.5f : 0.0f);
      if (along > -pitch.goal_area_x && room > his_along - along) {
        order.action = kRuns;
        if (angle(marks.players[i(whom)].wants_to, home) < 85.0f && along > goal) pace = kSprint;
      }
    }
    if (!comes && !mine.cuts_off) {
      float share = ramp_up(along, -box - 5.0f, 10.0f - box);
      if (const std::optional<float> next = next_from_line(true)) share = std::fmin(ramp_down(*next, 0.0f, 2.0f), share);
      const float stays = t.told(12) && mine.alone ? 3.0f : 0.0f;
      const bool near = along + 1.0f + share + stays + (faster + faster) > his_along || (t.since_kick_off < 6 * static_cast<uint32_t>(t.rate) && as >= 3);
      if (near && his_along > goal && along > goal + 1.0f) {
        if (pace > as) {
          if (pace <= 3) ++pace;
        } else {
          pace = as < kSprint ? as + 1 : as;
          MarkMemory memory = *d.memory;
          const bool quick = (kicking && Marking(marks, memory).runs(whom % kShapeMen)) || (c.players[i(whom)].has_style_0 && he.work == kHoldsShape);
          at_least(quick ? kSprint : 3);
        }
      }
    }
    if (along + 8.0f > his_along && std::fabs(own.z - target.z) > 8.0f && pace < kSprint) ++pace;
  }

  const float aside = std::fabs(target.z - own.z);
  if ((kept < pace || line > goal) && pace > 1) {
    if (up * now.x - up * own.x > 5.0f && up * ball.x - 4.0f > up * own.x && aside < 5.0f && as < pace) --pace;
    if (angle(goes, way) > 145.0f && as >= 3 && pace >= 3) --pace;
    if (metres_of(w.expected(whom) - w.expected(me)) > w.metres_at(12.9f) && as < pace && pace > 1) --pace;
    if (std::fabs(ball.z - now.z) > 30.0f && pace >= 2 && aside < 5.0f && ahead_of(own.x, target.x, 0.0f, up)) --pace;
  }
  const int32_t row = w.seat(Phase::defending, man).row;
  if (row == 2 && !t.line_mode && w.on_pitch(me).takes_part && t.men[i(man)].rank_from_line >= 7) --pace;

  const bool starts = t.since_kick_off < 4 * static_cast<uint32_t>(t.rate), holds = starts && row == 0;
  const bool press = (starts && row != 0 && t.attack_level >= (t.instructions[4] != 0 ? 3 : 2)) || t.line_mode;
  const float far = level(here, target);
  const bool forward = all_forward(), only_him = set_on_him(), steered = c.players[i(whom)].steered && !d.men[i(whom)].waits;
  if (forward || steered) {
    const float to_him = level(own, then), from_place = level(target, then);
    if (to_him > from_place && !(from_place >= 5.0f && w.set_on != whom) && !(turns_off && (!forward || to_him <= 4.0f)) && up * ball.x - 5.0f > goal) {
      if (to_him <= 2.5f) at_least(far > 2.5f ? 3 : pace);
      else if (far > 4.5f) pace = kSprint;
      else at_least(far > 2.5f ? 3 : far > 1.0f ? 2 : pace);
    }
  }
  const auto closes = [&](float much, float some) {
    if (far > much) pace = kSprint;
    else if (far > some) at_least(3);
  };
  const float apart = level(own, now);
  if ((w.set_on == whom || only_him || (t.attack_level >= 3 && up * ball.x > goal && !holds)) && apart > level(target, then) && !turns_off) {
    if (mine.alone && apart > 3.0f) closes(3.0f, 2.0f);
    else if (!mine.alone && apart > 2.0f) closes(2.0f, 1.5f);
  }
  if (with_ball == whom && pitch.penalty_area_half_width > std::fabs(now.z) && 15.0f - box > up * now.x && apart > 3.0f) closes(3.0f, 2.0f);
  if (press) closes(6.0f, 3.0f);
  if (pace < kSprint && c.players[i(whom)].waited_for) {   // 0x14096BBE0
    const float squared = level_squared(here, target);
    at_least(squared > 5.0f ? kSprint : squared > 3.0f ? 3 : squared > 1.5f ? 2 : 1);
    if (pace >= 3) order.action = kRuns;
  }
  if (!forward && !only_him) pace = spared_pace(w, man, target, pace);
  pace = std::clamp(pace, 1, kSprint);
  pace = std::min(pace, far < 0.8f ? 2 : far < 1.6f ? 3 : kSprint);
  if (is_tired(c, man) || (order.action == kWatches && pace >= kSprint)) order.action = kRuns;
}

// Where he looks for what comes next, before he minds his opponent.
Vec3 Following::looks_ahead(const CloserOrder& order) const {
  const PitchMeasures& pitch = t.pitch;
  Vec3 look = looks_without_ball(c, man);
  if (joins_attack(w, man)) return told.curves ? ball : look;
  if (waits_for_keeper(w, man, order.target)) return c.path->point(0).position;
  if (ahead_of(ball.x, own.x, -3.0f, up)) {
    const bool behind = std::sqrt(w.kept->goal_squared(me, -up)) > level(ball, {-up * pitch.goal.line, 0.0f, 0.0f});
    return behind && level(ball, own) > 15.0f && w.walker(me).pace >= 3 ? order.target : look;
  }
  const float aside = own.z - ball.z, side = aside > 0.0f ? 180.0f : 0.0f;
  const float share = ramp_down(up * own.x * -1.0f, pitch.penalty_area_x - 4.0f, pitch.penalty_mark_x) * ramp_down(std::fabs(t.own_lines().back - ball.x), 2.0f, 25.0f) * ramp_up(std::fabs(aside), 12.0f, 30.0f);
  if (share > 0.0f) {
    const float way = direction(own, ball);
    look = own;
    go(look, wrapped_degrees(turned_towards(way, side, off(way, side) * share)), 10.0f);
  }
  return look;
}

Vec3 Following::looks(const CloserOrder& order) const {
  const Vec3& target = order.target;
  Vec3 look = looks_ahead(order);
  if (look.y < 0.0f) look = looks_without_ball(c, man);
  if (covers() && heads_off(target, order.action)) {   // 0x1409C7E00
    look = own;
    go(look, own.z - ball.z <= 0.0f ? 0.0f : 180.0f, 10.0f);
    return look;
  }
  const float to_ball = direction(own, ball), ball_from_attack = off(attack, to_ball);
  if ((level_squared(own, target) > 2.0f && order.pace >= 2 && off(direction(own, target), to_ball) > 150.0f) || ball_from_attack < 35.0f || ball_from_attack > 145.0f || !has_whom()) return look;

  // He turns from there towards the middle between him and the opponent, so that he sees both.
  const Vec3& he = his();
  const float to_look = direction(own, look), middle = direction(own, {(own.x + he.x) * 0.5f, 0.0f, (own.z + he.z) * 0.5f}), apart = off(to_look, middle), facing = w.on_pitch(me).facing;
  const int side = up > 0.0f ? 1 : -1;
  float turned = std::fmin(apart * 0.5f, 45.0f);
  bool over_shoulder = false;
  if ((pitch_area(t.pitch, ball.x, ball.z, side) & kDeepWing) != 0 && (pitch_area(t.pitch, own.x, own.z, side) & kOtherPenaltyArea) != 0 && angle(home, facing) < 65.0f) {
    turned = 90.0f;
    over_shoulder = sign(turn(facing, turned_towards(to_look, middle, 90.0f))) != sign(turn(facing, to_look)) && angle(home, to_ball) > angle(home, facing);
  }
  if ((ahead_of(look.x, own.x, 0.0f, up) && apart > 90.0f) || apart > 150.0f) turned = 0.0f;
  const float way = over_shoulder ? wrapped_degrees(wrapped_degrees(facing) + sign(turn(facing, to_look)) * 145.0f) : turned_towards(to_look, middle, turned);
  Vec3 both{own.x, look.y, own.z};
  go(both, way, level(own, look));
  return both;
}

int32_t Following::covering_style(const CloserOrder& order) const {
  if (heads_off(order.target, order.action)) return 0;
  if (order.action != kWatches && order.pace >= 3) return kNoStyle;
  const int32_t now = c.players[i(me)].style;
  const float from_ball = level_squared(own, ball);
  if (level_squared(own, order.target) > square((now == kNoStyle ? 0.0f : 2.0f) + 7.0f)) return kNoStyle;
  if (square((now == 1 ? 1.5f : 0.0f) + 12.0f) > from_ball) return 1;
  return square((now == 2 ? 1.5f : 0.0f) + 18.0f) > from_ball ? 2 : kNoStyle;
}

int32_t Following::plain_style(const CloserOrder& order) const {
  const bool runs = order.pace >= 3 && order.action == kRuns;
  if (w.shape().roles[i(man)] == Role::none) return kNoStyle;
  const float from_ball = level_squared(own, ball), to_ball = direction(own, ball);
  if (t.has_ball) return order.pace >= 3 && order.action == kWatches && off(direction(own, order.target), to_ball) > 100.0f ? 3 : kNoStyle;
  if (runs) return kNoStyle;
  const int side = up > 0.0f ? 1 : -1;
  const auto area = [&](const Vec3& place, int of) { return pitch_area(t.pitch, place.x, place.z, of); };
  int32_t style = d.touch_restart == 4 && w.touch_kind == 3 && from_ball < 100.0f && order.pace <= 2 && (area(ball, side) & kOtherPenaltyArea) != 0 ? 2 : kNoStyle;
  const Walker& he = w.walker(me);
  const Vec3& end = he.way.count != 0 ? he.way.point[i(he.way.count - 1)] : he.way_end;
  if (from_ball > 42.25f && off(attack, to_ball) < 75.0f && off(attack, direction(own, end)) > 95.0f && !(up * own.x <= -12.0f && level_squared(own, end) <= 25.0f)) return 3;
  if (is_player(w.at_ball) && kicks_in_play(w.walker(w.at_ball).action) && (area(own, side) & kOtherPenaltyArea) != 0 && ((area(ball, 1) & kDeepWing) != 0 || from_ball < 144.0f)) style = 1;   // 1: a fault of the original
  return style;
}

int32_t Following::style(const CloserOrder& order) const {
  if (covers()) return covering_style(order);
  if (told.kind == kComesShort)
    if (const int32_t first = is_player(t.holder) ? t.holder : t.nearest_to_ball; is_player(first) && kicks_in_play(w.walker(first).action)) return 1;
  const bool stands_so = c.players[i(me)].style == 1;
  if ((stands_so ? 10.0f : 0.0f) + mine.matters > 70.0f && square((stands_so ? 5.0f : 0.0f) + 20.0f) > level_squared(own, ball)) return 1;
  return plain_style(order);
}
}  // namespace

CloserOrder follow_opponent(const CloserSight& sight, int man, RunTimes& times) {
  const Following s(sight, man);
  CloserOrder order;
  order.target = s.place();
  s.lay_way(order);
  s.choose_manner(order, times);
  const int32_t pace = s.w.walker(s.me).pace;   // 0x14096DAF0
  order.early = pace != 3 && pace != 4 && s.has_whom() && s.w.walker(s.whom).way.count == 0;
  order.looks_at = s.looks(order);
  order.style = s.style(order);
  return order;
}

}  // namespace pes::match
