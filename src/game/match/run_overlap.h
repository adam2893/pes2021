// The runs of a full back past the man with the ball, on the outside. For runs.cpp only.
// Source: PES2021.exe 1.01.00, match::ai::ActionSelectorOverlap (0x1425C6148): 0x140601580 (who goes), 0x1406013D0 (who no longer does).
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (runs_live.py).
#pragma once

#include "match/run_rules.h"
#include "match/team_tasks.h"

namespace pes::match {

struct OverlapRuns {
  const RunRules& r;
  TeamOrders& orders;
  int leader = RunRules::kNone;              // the own man with the ball, as the manager of the runs has him
  int32_t wanted = 0;

  void choose();
  bool ends(int man) const;

 private:
  static constexpr size_t i(int n) { return static_cast<size_t>(n); }
  // 1 and 2: the outer thirds of the pitch, 0: between them. 0x140A4D2C0
  int32_t third_of(const Vec3& place) const;
  bool line_allows(int man) const;           // where the ball must be before he may go, by how much the team attacks
  bool may_overlap(int man) const;           // 0x140641690
  bool has_way_past(int man) const;          // 0x140641F80
  bool must_stop(int man) const;             // 0x140640CC0
  bool has_kicked_for(int man) const;
  bool is_past_corner(int man) const;        // 0x140642370
  bool mate_runs_wide(int man) const;        // 0x1406421A0
  bool mate_is_wide(int man, int other, float ahead, float across, float edge, bool level_counts) const;
};

}  // namespace pes::match
