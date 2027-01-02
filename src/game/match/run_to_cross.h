// The runs into the box for a cross. For runs.cpp only.
// Source: PES2021.exe 1.01.00, match::ai::ActionSelectorCenteringGet (0x1425CDE88): 0x14061CCC0 (who goes), 0x14061A640 (who no longer does).
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (runs_live.py).
#pragma once

#include "match/run_rules.h"
#include "match/team_tasks.h"

namespace pes::match {

struct CrossRuns {
  static constexpr int kNone = RunRules::kNone;
  using Four = std::array<int, 4>;

  const RunRules& r;
  TeamOrders& orders;

  void choose();
  bool ends(int man) const;

  int32_t which_post(int man, const Four& four) const;      // 0x140617CA0; `four`: those who run in already

 private:
  static constexpr size_t i(int n) { return static_cast<size_t>(n); }
  int32_t rank_now(int man) const;           // of his task, 0x140A40110
  void send(int man, int32_t post);
  int32_t first_post(int man, const Four& four) const;
  bool stands_so(int man, const Four& chosen) const;        // one of those who go in already stands so that he would be in his way
  int mate_in_fan() const;                   // somebody offers himself behind the man with the ball
  bool past_halfway() const;
  void send_beside_goal();                   // 0x14061C120
  std::optional<Vec3> place_beside_goal(int man) const;
  std::optional<Vec3> place_in(const FreeRoom& room, int man) const;
  bool in_sector(int side, const Vec3& from, float metres, float way, float width, int32_t frames, int left_out, int and_this) const;
  bool needs_ground_ball(int man) const;
  float worth_of(const Vec3& place) const;
  float effort(int man, const Vec3& to) const;
  int32_t follower(int man) const;
  void send_to_edge();
  void send_tall_one();
  bool runs_back(int man) const;
  bool cross_is_off(int man) const;
  bool is_first_choice(int man) const;
};

}  // namespace pes::match
