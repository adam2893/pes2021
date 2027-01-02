// A man without a more urgent task goes to his place in the team's shape: where exactly, by which way, how fast, and whether he turns into a run or keeps his eyes on the ball.
// Source: PES2021.exe 1.01.00, the behaviour "base position" (0x14095E890 with 0x140956C30, 0x140957630, 0x14095EB10); the names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (walk_live.py), for what can_walk_to_place() accepts and with these exceptions,
// each of which is counted by the check: the search for a way around other men (0x140518CD0), which found one for 2 of 28 men in one stretch of the recorded match and for none in the others; the ways of the kinds of work 10 and 32 and
// of a pass and go, whose orders come from parts of the team's thinking that are not here yet; and the way back into the field after a corner (0x14095A770).
// That a man waits with his run until the ball can be played (0x140592120) is checked by hold_before_line_live.py; it changed the pace in 3 of 3,690 situations, all but 90 of them made up.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/walk_pace.h"

namespace pes::match {

struct WalkOrder {
  Vec3 target;
  bool joins = false;                        // he goes with the attack, and does not hold the shape
  int32_t corners = 0;                       // WayWish::corners: of a way with a bend 3, or 2 when it ends at the bend; 0: he is there
  std::array<Vec3, 3> corner;
  int32_t pace = 0;                          // 0 to 4
  int32_t action = 2;                        // 2 runs, 3 keeps his eyes on the ball while he goes
  bool along_line = false;                   // he runs along the offside line until he may go
  bool drops_off = false;                    // he comes back from a run that led to nothing
  bool sprints = false;                      // with the attack, as fast as he can
  float arrives_by = -1;                     // WayPlan::arrives_by
};

// Play only: what the original does at a restart is not here.
bool can_walk_to_place(const WalkSight& sight);
// Without `rules` he does not hold back before the offside line.
WalkOrder walk_to_place(const WalkSight& sight, int man, RunTimes& times, const RunRules* rules = nullptr);
// He may come to his place at his ease (ease_off). 0x14095B830
bool may_ease_off(const WalkSight& sight, int man, const WalkOrder& order);
// He turns to his way early (MoveOrder::early_turn). 0x14095C9D0
bool turns_early(const WalkSight& sight, int man, const WalkOrder& order);

// Its steps. `joins`: WalkOrder::joins.
Vec3 place_to_go(const WalkSight& sight, int man, bool joins);                                 // 0x140956C30
void lay_way(const WalkSight& sight, int man, bool joins, WalkOrder& order);                   // 0x140957630
void choose_manner(const WalkSight& sight, int man, bool joins, RunTimes& times, WalkOrder& order, const RunRules* rules = nullptr);   // 0x14095EB10
// The bend in the way back of a man who has a task, if there is one: first towards the own goal, then to the side. 0x140516F20
std::optional<Vec3> corner_on_way_back(const WalkSight& sight, int man, const Vec3& target);
// The same for every man without the ball. 0x140517740
std::optional<Vec3> corner_back_first(const WalkSight& sight, int man, const Vec3& target);

}  // namespace pes::match
