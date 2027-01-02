#include "match/pass_lanes.h"

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

#include "match/action_groups.h"
#include "match/first_defender.h"
#include "match/follow_opponent.h"
#include "match/game_sort.h"
#include "match/marking_rules.h"
#include "match/pitch_lines.h"
#include "match/walk_pace_rules.h"
#include "match/walk_to_place.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_up;
using math::turn;

namespace {

constexpr int32_t kRuns = 2, kWatches = 3, kPunts = 65, kSprint = 4;         // kinds of action; a pace
constexpr int32_t kPassAndGo = 36, kPullsWide = 43;                         // kinds of work that the team gives a man
constexpr int32_t kForwards = 2;                                           // a row
constexpr int32_t kCoach = 13, kMarksHim = 14, kStaysOut = 15;               // advanced instructions: all go forward; he looks after this opponent; this man takes no part (the names are guesses)
constexpr int32_t kLeastTier = 3;                                          // of the computer's level

struct Lanes : Marking {
  struct Opponent { int32_t player; float squared; };                        // and how far he is from the ball

  const CloserSight& c;
  const MarkerMemories& markers;
  const std::array<int32_t, kShapeMen> had;  // whom each man has shut out so far
  TeamOrders& orders;
  const Vec3& ball;                          // where everybody expects it
  const int32_t with_ball, first;            // the one of the others who has it or goes for it, and the own man who goes at him; 255: nobody
  const bool all;                            // all of them go forward

  Lanes(const CloserSight& sight, MarkMemory& marks, const MarkerMemories& memories, const std::array<int32_t, kShapeMen>& shut, TeamOrders& told)
      : Marking(sight.marks(), marks), c(sight), markers(memories), had(shut), orders(told), ball(t.ball), with_ball(ball_man()), first(sent_to_ball()), all(t.told(kCoach)) {}

  int32_t sent_to_ball() const {
    const auto he = std::ranges::find(t.men, static_cast<int32_t>(Task::to_ball), &ShapeMan::task);
    return he == t.men.end() ? kNone : mine(static_cast<int>(he - t.men.begin()));
  }
  bool free(int man) const;                                                  // 0x140634AC0
  std::vector<Opponent> opponents() const;                                   // 0x1406350C0
  Vec3 spot(const Opponent& he, int man) const;                              // 0x140634CB0
  std::optional<float> cost(const Opponent& he, int man, bool open) const;
  bool nobody_nearer(int32_t player, int man) const;
};

bool Lanes::free(int man) const {
  const int32_t me = mine(man), follows = m.follows[i(man)], action = w.walker(me).action;
  if (is_player(follows) && markers[i(man)].alone != 0 && first != me) return false;
  if (w.men[i(man)].kind == kPassAndGo || t.told(kMarksHim, follows) || action == 17 || action == 80 || action == 82 || action == 87) return false;
  return (t.attack_level >= 2 || row(man) == kForwards) && static_cast<int32_t>(role(man)) > 2 && me != shape.screening;
}

std::vector<Lanes::Opponent> Lanes::opponents() const {
  const float beyond = (t.pitch.half_width + 10.0f) * (ball.z >= 0.0f ? 1.0f : -1.0f);
  float middle = their_way();                // the lanes near to this way come first
  if (!all && t.instructions[5] == 0) middle = direction(ball, {ball.x, 0.0f, beyond});
  else if (!all && t.instructions[5] == 1 && std::fabs(ball.z) > t.pitch.penalty_area_half_width) middle = direction(ball, {ball.x, 0.0f, -beyond});
  struct Keyed { int32_t player; float away; };
  std::array<Keyed, kShapeMen> sorted;
  for (int n = 0; n < kShapeMen; ++n) sorted[i(n)] = {his(n), angle(middle, direction(ball, place(his(n))))};
  game_sort(sorted.data(), kShapeMen, [](const Keyed& a, const Keyed& b) { return a.away > b.away; });

  std::vector<Opponent> found;
  for (const auto [player, away] : sorted) {
    const float squared = level_squared(place(player), ball), way = direction(ball, place(player));
    const auto last = std::ranges::find(had.rbegin(), had.rend(), player);
    const int keeper_of_lane = last == had.rend() ? kNone : static_cast<int>(had.rend() - last) - 1;
    if (!all && away > (keeper_of_lane != kNone ? 5.0f : 0.0f) + 120.0f) continue;
    // Right at the ball he needs nobody: some man is there already.
    Vec3 ahead = ball, back = ball;
    go(ahead, way, 50.0f), go(back, math::wrapped_degrees(way + 180.0f), 50.0f);
    const auto there = [&](int man) { return man != keeper_of_lane && foot_on(ahead, back, place(mine(man))) && ((!all && squared + 9.0f > level_squared(place(mine(man)), ball)) || first == mine(man)); };
    bool taken = false;
    for (int man = 0; (all ? 1.0f : 2.0f) > squared && man < kShapeMen && !taken; ++man) taken = there(man);
    if (taken || !t.others[i(player % kShapeMen)].on_pitch || player == t.holder) continue;
    if (player != w.set_on && is_player(with_ball) && (player == with_ball || 64.0f > squared)) continue;
    if (squared <= 1600.0f) found.push_back({player, squared});
  }
  return found;
}

// On the way from the ball to where he is in a moment, as near to the man as that goes; when that is too close to the opponent, five metres before him.
Vec3 Lanes::spot(const Opponent& he, int man) const {
  Vec3 then = soon(he.player, w.frames(0.35f));
  const std::optional<Vec3> foot = foot_on(ball, then, place(mine(man)));
  if (foot && !(36.0f > he.squared - level_squared(ball, *foot))) return *foot;
  const float way = direction(then, ball);
  go(then, way, 5.0f);
  return then;
}

// Nobody of his own stands nearer to the opponent on the same side of him.
bool Lanes::nobody_nearer(int32_t player, int man) const {
  const float way = direction(place(player), place(mine(man)));
  for (const Neighbour& he : w.pitch->near[i(player)][i(t.side)]) {
    if (he.player == mine(man)) return true;
    if (is_player(he.player) && std::fabs(turn(direction(place(player), place(he.player)), way)) < 20.0f) return false;
  }
  return false;
}

// Metres to his place in that lane, more of them when he would have to come from behind the opponent; nothing when he is not to do it. `open`: the one with the ball has nobody before him.
std::optional<float> Lanes::cost(const Opponent& he, int man, bool open) const {
  const Vec3 &own = place(mine(man)), &other = place(he.player), &told = shape.places[i(man)];
  const bool chosen = he.player == w.set_on, kept = had[i(man)] == he.player, forward = row(man) == kForwards;
  const float more = kept ? 2.0f : 0.0f, shift = defence().back - up * t.own_lines().offside;
  if (!all && !chosen && up * other.x > advance_limit() + 5.0f) return {};
  if (up * t.own_lines().offside + 10.0f > up * own.x) return {};

  const Vec3 there = spot(he, man);
  float reach = forward ? 10.0f : 7.0f, far = 15.0f;
  if (t.secures_result) reach = 5.0f, far = 5.0f;
  if (t.needs_goals) far = 5.0f, reach = forward ? 5.0f : reach;
  if (all) reach = 30.0f, far = 30.0f;
  float metres = level(own, there);
  if (metres > more + far || (up * told.x - shift) - 3.0f > up * there.x + more) return {};
  const float ahead = t.instructions[4] == 1 && !forward ? 3.0f : 7.0f;
  if (mine(man) != first && up * there.x > ((up * told.x - shift) + ahead) + more) return {};
  if (level(told, there) > reach + more) return {};
  if (chosen && !(up * ball.x > up * own.x) && !(up * other.x > up * own.x)) {
    const float angle = open_angle(own, other), side = kept ? 5.0f : 10.0f, behind = kept ? 7.5f : 15.0f;
    metres = ((side * ramp_up(angle, 0.0f, 30.0f) + metres) + side * ramp_up(angle, 30.0f, 60.0f)) + behind * ramp_up(angle, 60.0f, 150.0f);
  }
  if (!all) {
    if (!chosen && !forward && up * there.x > (up * ball.x - 5.0f) + more && up * there.x > up * told.x + more) return {};
    if (row(man) == 0 && up * there.x > (up * t.own_lines().offside + 3.0f) + more) return {};
    if (orders[i(man)].task == Task::marks && !chosen && !open) {
      const Vec3& end = w.walker(he.player).way_end;
      if (up * other.x > up * own.x + more || 25.0f > level_squared(own, end) || up * other.x > up * end.x + more) return {};
    }
  }
  return nobody_nearer(he.player, man) ? std::optional(metres - more) : std::nullopt;
}

}  // namespace

void close_lanes(const CloserSight& sight, const MarkMemory& marks, const MarkerMemories& markers, std::array<int32_t, kShapeMen>& shuts_out, TeamOrders& orders) {
  const ShapeSight& t = sight.team();
  const WalkSight& w = sight.around();
  MarkMemory follows = marks;
  const Lanes of(sight, follows, markers, shuts_out, orders);
  const int32_t frame = sight.marks().frame;
  for (size_t n = 0; n < kShapeMen; ++n) {
    if (!is_player(shuts_out[n])) continue;
    if (orders[n].task == Task::shuts_out) orders[n].clear(frame);
    shuts_out[n] = kNobodyInShape;
  }
  if (t.has_ball || t.in_hands || sight.defenders->level / 100 < kLeastTier || t.part != 1) return;

  std::array<int, kShapeMen> men;            // those who are free for it, the nearest to the ball first
  for (int n = 0; n < kShapeMen; ++n) men[static_cast<size_t>(n)] = n;
  std::ranges::stable_sort(men, {}, [&](int n) { return level_squared(w.place(t.player(n)), t.ball); });
  const auto last = std::ranges::remove_if(men, [&](int n) { return !t.men[static_cast<size_t>(n)].on_pitch || !of.free(n); }).begin();

  const std::vector<Lanes::Opponent> others = of.opponents();
  const bool open = has_open_way(w, sight.defenders->ball_in_tenth);
  int given = 0;
  for (const Lanes::Opponent& he : others) {
    if (given >= (of.all ? 5 : 4)) break;
    float least = 500.0f;
    size_t best = kNobodyInShape;
    for (auto man = men.begin(); man != last; ++man) {
      if (is_player(shuts_out[static_cast<size_t>(*man)])) continue;
      if (const auto metres = of.cost(he, *man, open); metres && least > *metres) least = *metres, best = static_cast<size_t>(*man);
    }
    if (best == kNobodyInShape) continue;
    shuts_out[best] = he.player, ++given;
    const int32_t task = orders[best].task, player = t.player(static_cast<int>(best));
    const bool besides = (task == Task::marks || task == Task::covers) && !t.told(kMarksHim, marks.follows[best]) && he.player == w.set_on && !open && markers[best].alone == 0;
    if ((outranks(Task::shuts_out, task, w.men[best]) || besides) && !t.told(kStaysOut, player) && of.first != player) orders[best].give(Task::shuts_out, frame);
  }
  for (size_t n = 0; n < kShapeMen; ++n) {
    if (orders[n].task != Task::shuts_out || w.men[n].kind == kPullsWide) continue;
    const auto he = std::ranges::find(others, shuts_out[n], &Lanes::Opponent::player);
    if (he != others.end()) orders[n].place = of.spot(*he, static_cast<int>(n));
  }
}

namespace {

// 0x1409C6E20
int32_t pace_in_lane(const CloserSight& c, int man, const Vec3& target, RunTimes& times) {
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  MarkMemory marks = *c.defenders->memory;
  const Marking team(c.marks(), marks);
  PaceRules h(w, man, target, times);
  const float squared = h.squared, up = t.up;
  const bool all = t.told(kCoach), forward = h.defends.row == kForwards, waits = forward && up * t.ball.x > team.advance_limit();
  const int32_t shut = c.shuts_out[static_cast<size_t>(man)];
  h.pace = waits && squared < 1.0f ? 1 : squared < (waits ? 9.0f : 4.0f) ? 2 : 3;
  // The one with the ball looks for him.
  if (const int32_t whom = is_player(t.holder) ? t.holder : t.receiver; (!forward || all) && is_player(whom) && is_player(shut) && level_squared(w.place(whom), w.place(shut)) < 400.0f &&
      angle(w.pitch->bearing[static_cast<size_t>(whom)][static_cast<size_t>(shut)], direction(w.place(whom), c.looks_at[static_cast<size_t>(whom)])) < 60.0f)
    ++h.pace;
  if (level_squared(t.ball, target) > 625.0f && h.pace >= 2) --h.pace;
  h.in_time();
  if (up * target.x > up * h.p.x + 2.0f && !all && has_open_way(w, c.defenders->ball_in_tenth)) h.pace = std::min(h.pace, 2);
  const auto hurries = [&] { if (squared > 4.0f) h.pace = kSprint; else if (squared < 0.25f) h.pace = 2; };
  if (shut == w.set_on) {
    const int32_t with_ball = is_player(t.holder) ? t.holder : t.other_nearest;
    const std::optional<Vec3> foot = is_player(with_ball) && is_player(shut) ? foot_on(w.place(with_ball), w.place(shut), h.p) : std::nullopt;
    if (!foot || level(h.p, *foot) > 1.0f) hurries();
  }
  h.pace = spared_pace(w, man, target, h.pace);
  if (all) hurries();
  return h.pace;
}

// 0x1409C6C20
int32_t style_in_lane(const CloserSight& c, int man, const CloserOrder& order) {
  constexpr int32_t kKeeperHasIt = 3;
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  if (t.in_hands) return kKeeperHasIt;
  const int32_t me = t.player(man), holder = t.holder;
  if (is_player(holder) && w.walker(holder).action != kPunts) {
    const bool already = c.players[static_cast<size_t>(me)].style == 1;
    if (level_squared(w.place(me), order.target) <= square((already ? 1.0f : 0.0f) + 3.0f) &&
        (already ? 15.0f : 0.0f) + 60.0f > angle(w.on_pitch(holder).facing, w.pitch->bearing[static_cast<size_t>(holder)][static_cast<size_t>(me)]))
      return 1;
  }
  return plain_style(c, man, order);
}

}  // namespace

CloserOrder stand_in_lane(const CloserSight& sight, int man, RunTimes& times) {
  const WalkSight& w = sight.around();
  const Vec3& own = w.place(w.player(man));
  CloserOrder order;
  order.target = covered_place(sight, man);
  const auto by = [&](const std::optional<Vec3>& corner) {
    if (corner) order.corner = {own, *corner, order.target}, order.corners = 3;
    return corner.has_value();
  };
  order.bends = by(corner_for_presser(sight, man, order.target));
  if (!order.bends && !by(corner_on_way_back(w, man, order.target))) by(corner_back_first(w, man, order.target));
  order.pace = pace_in_lane(sight, man, order.target, times);
  order.action = order.pace >= kSprint || is_tired(sight, man) ? kRuns : kWatches;
  order.early = true;
  order.looks_at = looks_without_ball(sight, man);
  order.style = style_in_lane(sight, man, order);
  return order;
}

}  // namespace pes::match
