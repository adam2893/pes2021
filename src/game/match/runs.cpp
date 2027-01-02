// The manager of the runs. Source: PES2021.exe 1.01.00, 0x140525530.
#include "match/runs.h"

#include "match/run_overlap.h"
#include "match/run_to_cross.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
constexpr size_t i(int n) { return static_cast<size_t>(n); }

// 0x140A4F520, the part about this kind
int32_t overlaps_wanted(const ShapeSight& team, const WalkSight& around) {
  if (team.attack_level == 0) return 0;
  if (!team.told(4) && around.holder_wishes[1] < 2) return 1;
  return team.attack_level > 1 ? 2 : 1;
}

void count_down(const RunSight& s, const RunRules& r, RunMemory& memory) {
  const float rate = r.t.rate;
  for (int n = 0; n < kShapeMen; ++n) {
    int32_t &rests = memory.rests[i(n)], &pulled = memory.pulled[i(n)];
    const bool runs = r.runs(n);
    if (rests == 0) {
      if (runs) rests = static_cast<int32_t>(rate * 2.0f + 0.5f);
    } else if (!runs) {
      rests = r.w.at_ball == r.mine(n) ? 0 : rests - 1;
    }
    const bool pulls = (*s.before)[i(n)].task == Run::pulls_away;
    if (pulled == 0) {
      if (pulls) pulled = static_cast<int32_t>(rate * 0.3f + 0.5f);
    } else if (!pulls) {
      --pulled;
    }
  }
}
}  // namespace

void choose_runs(const RunSight& s, RunMemory& memory, TeamOrders& orders) {
  const RunRules r(s);
  const ShapeSight& t = r.t;
  int32_t leader = t.holder;
  if (!RunRules::is_player(leader)) leader = t.nearest_to_ball;
  if (!RunRules::is_player(leader)) leader = t.receiver;
  if (memory.leader != leader || memory.level != t.attack_level) {
    memory.leader = leader, memory.level = s.attack_level;
    memory.overlaps = overlaps_wanted(t, r.w);
  }
  count_down(s, r, memory);

  OverlapRuns past{r, orders, leader, memory.overlaps};
  CrossRuns cross{r, orders};
  const auto give_up = [&](int32_t run, const auto& runs) {
    constexpr int32_t kSentKind = 48;        // WalkMan::kind (open)
    for (int n = 0; n < kShapeMen; ++n) {
      if (orders[i(n)].task != run || (s.kinds[i(n)] != kSentKind && s.given[i(n)] == Task::offers_himself)) continue;
      if (!r.on_pitch(n) || s.men[i(n)].out_of_it || runs.ends(n)) orders[i(n)].clear(r.m.frame);
    }
  };
  give_up(Run::overlap, past), give_up(Run::to_cross, cross);
  past.choose();
  if (s.into_the_box) cross.choose();
}

}  // namespace pes::match
