// Who runs into a free room behind or beside the others, and where: the kind of run that the original's teams use most (task 30, "Chance").
// Source: PES2021.exe 1.01.00, its method table 0x1425C61B0; the addresses are at each function. The names are probable.
// fidelity: see the live check (space_runs_live.py).
#pragma once

#include <cstdint>
#include <type_traits>

#include "match/space_rules.h"

namespace pes::match {

// What the choice keeps from one time to the next. Part of the match state: plain values, no padding.
struct SpaceRunMemory {
  int32_t called = kNobodyInShape;           // +672: who was sent beside the man with the ball, until he has it himself, 0 to 21
  int32_t since = 0;                         // +668: the frame of it
};
static_assert(std::is_trivially_copyable_v<SpaceRunMemory>);

// Who could run now, and the runs for which somebody is chosen at once. Men are counted from 0 to 10.
struct SpaceCandidates {
  static constexpr int kNone = kNobodyInShape;
  uint32_t men = 0;                          // a bit for each
  int past_wing = kNone;                     // +676: he has just passed the ball out on the wing and goes on along it
  int wing_play = kNone;                     // +680: a play sends the winger inside while another one crosses
  int beside_holder = kNone;                 // +696: he comes out from behind the man with the ball
  int round_ball = kNone, past_line = kNone, before_goal = kNone;   // +700, +704, +708: after a short pass he goes on for the return
};

struct SpaceRuns : SpaceRules {
  // `now`: the orders of this frame, as far as they are given.
  SpaceRuns(const SpaceSight& sight, const TeamOrders& orders) : SpaceRules(sight), now(orders) {}

  SpaceCandidates candidates(SpaceRunMemory& memory) const;      // 0x140606CD0

  bool team_goes(bool counter) const;        // 0x1405938A0: the moment is good enough for a run; `counter`: of the kind 31
  bool ball_is_settled() const;              // 0x140593290
  bool gets_through_ball(int man) const;     // 0x140A54130 with 3: the man of the team at the ball has one ordered for him
  bool comes_back(int man) const;            // 0x14060A4D0: he is past the line and may start again
  bool just_ran(int man) const;              // 0x14060A750: his last run has just ended offside
  bool goes_on_wing(int man) const;          // 0x140608570
  bool goes_in_for_cross(int man) const;     // 0x1406087A0
  bool comes_out(int man) const;             // 0x140609350
  int after_short_pass(int man) const;       // 0x140608AC0: 0, or 20 to 22 for the three runs of SpaceCandidates
  bool goes_before_goal(int man) const;      // 0x140608F40
  bool goes_round_ball(int man) const;       // 0x140607E00
  bool goes_past_line(int man) const;        // 0x140608180
  bool has_diagonal(int man) const;          // 0x14059F250
  bool others_come_first(int man) const;     // 0x140609B40: the ball is loose, and one of them who goes for it is near his way
  bool behind_back(int man) const;           // 0x140609E60: the man at the ball turns, and he runs behind his back
  bool hides_well(int man) const;            // 0x1406046B0: false when somebody with the style 3 would leave a place where he can have the ball
  bool can_be_found(int man) const;          // 0x14060A100: a pass through the middle would reach him
  bool has_style_for_it(int man) const { return has_style(man, 0) || (has_style(man, 9) && !beyond(man, -10.0f)); }      // 0x1405C0F00 with 30: his playing style is made for such a run
  bool somebody_at(int32_t stage) const;     // 0x1406098A0

  const TeamOrders& now;

 protected:
  Role plays_as(int man) const { return s.shape->roles[i(man)]; }        // in the shape of this frame

 private:
  bool may_begin(int man, bool quick, bool settled, int beside, float farther) const;    // the last part of 0x140606CD0
};

}  // namespace pes::match
