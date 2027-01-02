// Which of those who could run into a free room are sent, and with what: the choice of the run 30 ("Chance"), after space_runs.h (who could) and space_places.h (where to).
// Source: PES2021.exe 1.01.00, 0x140602060 with the fifth method of the table 0x1425C61B0; the addresses are at each function. The names are probable.
// fidelity: see the live check (space_choice_live.py).
#pragma once

#include "match/space_places.h"

namespace pes::match {

struct SpaceChoice : SpacePlaces {
  // `orders`: of this frame; choose() writes into them.
  SpaceChoice(const SpaceSight& sight, TeamOrders& orders) : SpacePlaces(sight, orders), given(orders) {}

  // `wanted`: how many runs of the kind the team wants at once. Also when it has enough of them one more is given: somebody else may have to end his run for it. 0x140602060
  void choose(SpaceRunMemory& memory, int wanted) const;
  bool is_near_play(int man) const;          // 0x140601D80
  bool mate_goes(int man) const;             // 0x1405AC450: one of the two whom the team has put together runs already

 private:
  float worth_of(int man, const Vec3& to, const SpaceCandidates& who, const SpaceFound& found, SpaceRunMemory& memory, TaskManner& manner) const;   // 0x140606060
  float crowd_worth(int man) const;          // 0x1406065B0
  bool goes_inside(int man, const Vec3& to) const;   // 0x140609970: the place lies to the side on which he sees the goal
  void end_surplus(int surplus, uint32_t ends) const;

  TeamOrders& given;
};

}  // namespace pes::match
