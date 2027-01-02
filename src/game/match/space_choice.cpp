#include "match/space_choice.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "math/ramp.h"
#include "match/action_groups.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn;

namespace {
// Why he is sent: the first number of the manner of his run.
struct Why {
  static constexpr int32_t in_gap = 1, beside_holder = 2, beside_ball = 3, after_pass = 4, past_wing = 11, far_side = 13, into_crowd = 14, plays_on = 15, wing_play = 16, past_marker = 18, round_ball = 20, past_line = 21, before_goal = 22;
};
int32_t why(const TaskManner& manner) {
  int32_t v;
  std::memcpy(&v, manner.data(), sizeof v);
  return v;
}
}  // namespace

bool SpaceChoice::is_near_play(int man) const {
  const Vec3& p = his(man);
  const float edge = pitch.penalty_area_x, deep = ball_up();
  if (has_style(man, 0)) return true;
  if (s.early_before && (!ahead(ball, p, 8.0f) || edge - 22.0f > deep)) return true;
  if (edge - 15.0f > deep && is_player(t.holder) && guarded(t.holder, up_way, 90.0f, 12.0f, true)) return true;
  if (edge - 17.0f > deep) return false;
  if (deep > edge - 2.0f && std::fabs(ball.z) > pitch.penalty_area_half_width) return true;
  const float far = square(p.z - ball.z) + square(p.x - ball.x);
  const bool before_it = pitch.goal_area_half_width > std::fabs(p.z);
  return far < 225.0f || (far < 484.0f && before_it) || (far < 676.0f && beyond(man, -5.5f) && up * p.x > edge - 10.0f && before_it);
}

bool SpaceChoice::mate_goes(int man) const {
  const int32_t he = mine(man);
  if (!a.together.known || (a.together.first != he && a.together.second != he)) return false;
  const int32_t mate = a.together.first == he ? a.together.second : a.together.first;
  const int32_t does = now[is_player(mate) ? i(mate % kShapeMen) : 0].task;
  return (does >= 29 && does <= 33) || does == 36 || does == 37 || does == 39 || does == 44;
}

bool SpaceChoice::goes_inside(int man, const Vec3& to) const {
  const float goal = math::wrapped_degrees(w.kept->from_goal(mine(man), up) + 180.0f);
  return side_of(goal) == side_of(direction(his(man), to));
}

float SpaceChoice::crowd_worth(int man) const {
  Vec3 to{};
  const float z = his(man).z, worth = crowd_place(man, false, to);
  float v = 100.0f - ramp_down(worth, 45.0f, 100.0f) * 10.0f;
  v = v - ramp_up(std::fabs(z - ball.z), 8.0f, 15.0f) * 5.0f;
  v = v - ramp_up(std::fabs(to.z - ball.z), 8.0f, 15.0f) * 5.0f;
  v = v - ramp_up(std::fabs(to.z - z), 4.0f, 10.0f) * 5.0f;
  if (plays_as(man) >= Role::second_striker) v = v + -3.0f;
  if (kicks_in_play(w.walker(mine(man)).action)) v = v + -5.0f;
  return v;
}

float SpaceChoice::worth_of(int man, const Vec3& to, const SpaceCandidates& who, const SpaceFound& found, SpaceRunMemory& memory, TaskManner& manner) const {
  if (to.y < 0.0f) return 0.0f;
  const uint32_t bit = 1U << man;
  const auto as = [&](int32_t reason, int32_t second, int32_t third, std::array<uint8_t, 7> flags) {
    manner = {};
    const std::array<int32_t, 4> numbers{reason, 0, second, third};
    std::memcpy(manner.data(), numbers.data(), sizeof numbers);
    std::ranges::copy(flags, manner.begin() + 16);
  };
  constexpr std::array<uint8_t, 7> kUsual{0, 1, 1, 0, 1, 1, 1}, kSent{0, 1, 0, 0, 1, 1, 1}, kAtOnce{1, 1, 0, 0, 1, 1, 1}, kOnWing{1, 0, 0, 0, 1, 0, 1};
  float worth = 100.0f;
  if ((found.in_gap & bit) != 0) {
    as(Why::in_gap, goes_inside(man, to) ? 2 : 0, 0, kUsual);
  } else if ((found.beside_holder & bit) != 0) {
    as(Why::beside_holder, 0, 0, kSent);
    memory = {.called = mine(man), .since = m.frame};
  } else if ((found.beside_ball & bit) != 0) {
    as(Why::beside_ball, 0, 0, kUsual);
  } else if ((found.after_pass & bit) != 0) {
    as(Why::after_pass, 0, 1, kAtOnce);
  } else if (who.past_wing == man) {
    as(Why::past_wing, 0, 1, kOnWing);
  } else if (who.wing_play == man) {
    as(Why::wing_play, 0, 1, kAtOnce);
  } else if ((found.into_crowd & bit) != 0) {
    worth = crowd_worth(man);
    as(Why::into_crowd, 0, 0, kSent);
  } else if (found.far_side == man) {
    as(Why::far_side, 0, 1, kSent);
  } else if (found.plays_on == man) {
    as(Why::plays_on, 0, 1, kSent);
  } else if (found.past_marker == man) {
    as(Why::past_marker, 2, 0, kSent);
  } else if (who.round_ball == man || who.past_line == man || who.before_goal == man) {
    as(who.round_ball == man ? Why::round_ball : who.past_line == man ? Why::past_line : Why::before_goal, 0, 1, kSent);
  } else if (now[i(man)].task == Run::pulls_away && now[i(man)].next_648 == 5) {
    as(0, 0, 0, kSent);
  }
  return up * his(man).x + worth;
}

void SpaceChoice::end_surplus(int surplus, uint32_t ends) const {
  std::vector<Keyed> list;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && runs(n)) list.push_back({n, s.worth[i(n)]});
  sort_by_key(list);
  for (const Keyed& he : list) {
    if (surplus <= 0) return;
    if (given[i(he.man)].task != Run::chance || (ends >> he.man & 1U) == 0) continue;
    given[i(he.man)].clear(m.frame);
    --surplus;
  }
}

void SpaceChoice::choose(SpaceRunMemory& memory, int wanted) const {
  int have = static_cast<int>(std::ranges::count(now, Run::chance, &ManOrders::task));
  const SpaceCandidates who = candidates(memory);
  struct Choice {
    Vec3 to{0.0f, -1.0f, 0.0f};
    TaskManner manner = manner_of(Run::chance);
  };
  std::array<Choice, kShapeMen> choices;
  std::array<Keyed, kShapeMen> list;         // the best first; the original sorts all eleven
  SpaceFound found;
  for (int n = 0; n < kShapeMen; ++n) {
    Choice& his_choice = choices[i(n)];
    float worth = 0.0f;
    if ((who.men >> n & 1U) != 0) {
      if (const std::optional<Vec3> to = place_for(n, who, memory, wanted, found)) his_choice.to = *to;
      worth = worth_of(n, his_choice.to, who, found, memory, his_choice.manner);
    }
    list[i(n)] = {n, worth};
  }
  if (std::ranges::none_of(list, [](const Keyed& he) { return he.key != 0.0f; })) return;
  std::ranges::stable_sort(list, [](const Keyed& p, const Keyed& q) { return p.key > q.key; });
  bool one_in_crowd = false;
  for (const Keyed& he : list) {
    if (he.key <= 0.0f) break;
    const Choice& his_choice = choices[i(he.man)];
    const int32_t reason = why(his_choice.manner);
    if (reason != Why::far_side && !is_near_play(he.man) && mate_goes(he.man)) continue;
    if (reason == Why::into_crowd && one_in_crowd) continue;
    ManOrders& order = given[i(he.man)];
    order.give(Run::chance, m.frame);
    order.manner = his_choice.manner, order.place = his_choice.to, order.next_648 = 0;
    one_in_crowd = one_in_crowd || reason == Why::into_crowd;
    if (++have >= wanted) break;             // the original also stops when it has eleven of them
  }
  if (have > wanted) end_surplus(have - wanted, found.ends);
}

}  // namespace pes::match
