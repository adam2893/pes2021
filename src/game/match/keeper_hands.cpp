#include "match/keeper_hands.h"

#include <cmath>
#include <utility>

#include "match/kick_motion.h"
#include "match/pitch_math.h"
#include "match/player_move_rules.h"
#include "match/save_decision.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {

constexpr int32_t kCatches = 56;             // a kind of action
// Kinds of work.
constexpr int32_t kKeepsIt = static_cast<int32_t>(KeeperTask::after_catch), kPuntsIt = static_cast<int32_t>(KeeperTask::punts), kThrowsIt = static_cast<int32_t>(KeeperTask::throws),
                  kThrowsFar = static_cast<int32_t>(KeeperTask::throws_into_space);

struct Hands {
  const HandsSight& v;
  const WalkSight& around = v.around;
  const ShapeSight& team = *around.team;
  const int32_t others = 1 - team.side, rate = static_cast<int32_t>(team.rate);

  const PitchPlayer& he() const { return around.on_pitch(v.player); }
  float metres_to_other(int32_t player) const {   // 0x140A4DCC0
    const Neighbour& n = around.pitch->near[static_cast<size_t>(player)][static_cast<size_t>(others)][0];
    return n.player == kNobodyInShape ? -1.0f : std::sqrt(n.distance_squared);
  }
  // Nobody of the others is near him in a moment, he is about where his way ends, and the goalkeeper looks at him.
  bool is_ready(int32_t man, float metres) const {
    const int32_t moment = around.frames(0.1f);
    const Vec3& at = around.place(man);
    return around.side_within(others, around.expected_place(man, moment), metres, moment) == 0 && level_squared(at, around.walker(man).way_end) <= 225.0f && angle(he().facing, direction(he().position, at)) <= 45.0f;
  }
  // In half a second somebody would be there as soon as he. 0x14050A4A0
  bool is_covered(int32_t man) const {
    const auto soon = [&](int32_t player) { return plus(around.place(player), static_cast<float>(rate >> 1), around.on_pitch(player).velocity); };
    const Vec3 there = soon(man);
    const int32_t other = around.nearest_to(there, others);
    return level_squared(there, soon(other)) < 196.0f || around.pitch->near[static_cast<size_t>(v.player)][static_cast<size_t>(others)][0].distance_squared < 64.0f;
  }

  // Of his men so far away and more or less up the pitch: the first who suits, or a later one who has less room. `first_counts`: the room of the first, too.
  template <class Suits>
  int32_t mate(float least, float most, bool first_counts, Suits suits) const {
    int32_t best = kNobodyInShape;
    float room = 1000.0f;
    for (const Neighbour& n : around.pitch->near[static_cast<size_t>(v.player)][static_cast<size_t>(team.side)]) {
      if (n.player == kNobodyInShape || !around.on_pitch(n.player).takes_part) continue;
      if (n.distance_squared > most * most) break;
      if (!(least * least <= n.distance_squared)) continue;
      const float his = metres_to_other(n.player);
      if (!suits(n.player, his) || angle(around.pitch->bearing[static_cast<size_t>(v.player)][static_cast<size_t>(n.player)], around.kept->goal(team.up).ball_way) > 80.0f) continue;
      if (best != kNobodyInShape && !(room > his)) continue;
      if (best != kNobodyInShape || first_counts) room = his;
      best = n.player;
    }
    return best;
  }
  int32_t far_throw() const {
    const float least = (team.instructions[1] == 1 ? 8.0f : 0.0f) + v.reach.far_throw_room;
    return mate(v.reach.far_throw_least, v.reach.throw_most_far, false, [&](int32_t, float room) { return !(least > room); });
  }
  int32_t low_punt() const {
    return mate(v.reach.low_punt_least, v.reach.low_punt_most, true, [&](int32_t, float room) { return v.reach.low_punt_room <= room; });
  }
  int32_t near_throw() const {
    return mate(v.reach.throw_least, v.reach.throw_most, true, [&](int32_t man, float) { return !team.in_play || !is_covered(man); });
  }
};

}  // namespace

int32_t play_from_hands(const HandsSight& v, HandsPlan& plan) {
  const Hands h{v};
  const ShapeSight& team = h.team;
  const int32_t action = h.around.walker(v.player).action;
  const auto next = [&](int32_t task, int32_t to) { plan.next = task, plan.to = to; };
  if (action == kDropsBall) return static_cast<int32_t>(KeeperTask::keeps_place);
  const bool sends = action == kPunt || action == kKeeperThrow;
  if (team.in_play && v.held_frames >= 5 * h.rate) {   // the laws give him no longer
    if (h.metres_to_other(v.player) > 20.0f && h.he().gait == kGaitStands) return static_cast<int32_t>(KeeperTask::drops_ball);
    if (sends) return kPuntsIt;
    if (plan.next != 0) return std::exchange(plan.next, 0);
    next(kPuntsIt, kNobodyInShape), plan.low = false;
    return kKeepsIt;
  }
  if (plan.next != 0) return std::exchange(plan.next, 0);
  if (!v.counters && (angle(h.he().facing, h.around.up_way()) > 15.0f || v.held_frames <= h.rate)) return kKeepsIt;
  if (sends || action == kCatches) return kKeepsIt;

  plan.low = plan.high = false;
  int32_t tall = kNobodyInShape, height = 0;   // of the forwards
  for (int32_t n = 0; n < kShapeMen; ++n) {
    const int32_t man = team.player(n);
    if (man == v.player) continue;
    const auto i = static_cast<size_t>(n);
    if (h.around.shape().roles[i] >= Role::second_striker && v.heights[i] >= height) tall = man, height = v.heights[i];
    if (!v.asks[i]) continue;
    const float most = v.throws_far ? 40.0f : 30.0f;
    const bool far = most * most <= h.around.pitch->distance_squared(v.player, man);
    next(far ? kPuntsIt : kThrowsIt, man), plan.low = far && v.low_punts;
    return kKeepsIt;
  }
  for (const PlannedPass& play : v.plans) {
    if (play.man == kNobodyInShape || !(play.kind == 0 || (play.kind == 1 && v.counters))) continue;
    if (play.kind == 1) {
      if (h.is_ready(play.man, 5.0f)) next(kPuntsIt, play.man), plan.low = true;
      return kKeepsIt;
    }
    const float far = h.around.pitch->distance_squared(v.player, play.man);
    if (!v.counters) {
      if (far >= 1024.0f || v.held_frames >= 4 * h.rate) next(kThrowsFar, play.man);
    } else if (far <= 1024.0f && h.is_ready(play.man, 10.0f)) {
      next(kThrowsIt, play.man);
    }
    return kKeepsIt;
  }
  if (team.in_play) {
    if (v.counters) return kKeepsIt;
    if (team.needs_goals && tall != kNobodyInShape) {
      next(kPuntsIt, tall), (v.low_punts && height < 180 ? plan.low : plan.high) = true;
      return kKeepsIt;
    }
    if (const int32_t to = v.throws_far ? h.far_throw() : kNobodyInShape; to != kNobodyInShape) return next(kThrowsFar, to), kKeepsIt;
    if (const int32_t to = v.low_punts ? h.low_punt() : kNobodyInShape; to != kNobodyInShape) return next(kPuntsIt, to), plan.low = true, kKeepsIt;
  } else if (v.held_frames < 2 * h.rate) {
    return kKeepsIt;
  }
  if (const int32_t to = h.near_throw(); to != kNobodyInShape) next(kThrowsIt, to);
  return kKeepsIt;
}

}  // namespace pes::match
