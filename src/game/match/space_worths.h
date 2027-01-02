// What a team works out once for all of its runs into free rooms: how good each lane is for each man, how good the places are to which the men run, and whether a crowd goes for the goal.
// Source: PES2021.exe 1.01.00, the addresses are at each function. The names are probable.
// fidelity: see the live check (space_worths_live.py).
#pragma once

#include "match/space_runs.h"

namespace pes::match {

struct SpaceWorths : SpaceRuns {
  using SpaceRuns::SpaceRuns;

  // The lanes of a quarter of the men, whose turn it is in this frame; those of the others, and the lanes that are far beside him, stay as they were. After the orders of this frame. 0x1404F8C70
  void judge_lanes(LaneWorths& worths) const;
  std::array<float, kShapeMen> judge_runs() const;           // 0x140500A00: of the place to which his run leads; 0 for whoever does not run

 private:
  std::vector<forming::Keyed> last_row_before(int man) const;
  float taken_off(int man, int mate, const Vec3& lane, float way_left) const;
  bool gets_in_ball_mans_way(int man, const Vec3& lane, const Vec3& ball_man) const;
};

// Of the team that has the ball.
Crowd crowd_before_goal(const RunRules& rules);

}  // namespace pes::match
