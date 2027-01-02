// The runs of the men without the ball while their team has it: who runs into the box for a cross, who goes past the man with the ball on the outside, who runs into a free room. The team decides it
// every second frame, one kind of run after the other, and gives it as a task.
// Source: PES2021.exe 1.01.00, 0x140525530 (match::ai::ActionSelectorManager) with 0x140600D30, 0x140600E40 and 0x140A4F520 (how many it wants of each kind). The names of the kinds follow the
// original's classes; the others are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (runs_live.py), for the kinds that are here.
// placeholder (PH-21): the other kinds of runs are never given: into a free room (ChanceSpaceRun, 30), at a counter attack (31), from the second row (29), behind the line (32), diagonally (33), to the
// goal (42), as a post for the others (43), and out of the crowd (47).
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <type_traits>

#include "match/closer_sight.h"
#include "match/free_rooms.h"

namespace pes::match {

struct Run {
  static constexpr int32_t second_line = 29, chance = 30, counter = 31, line_break = 32, diagonal = 33, to_cross = 38, overlap = 39, overlap_back = 40, to_goal = 42, post = 43, pulls_away = 47;
};
// It counts as a run. `stage`: RunMan::stage. 0x1405A4790
bool is_run(int32_t task, int32_t stage);

// Of each man of the team, beside what the other sights have. `listed`: as the roster has him, and not as he is now.
struct RunMan {
  int32_t stage = 0;                         // of the run he is on (ActB +192)
  float way_left = 0;                        // metres to the end of his way (0x140A760E0)
  bool out_of_it = false;                    // ActB +196 (open)
  int32_t next_action = 0;                   // what he does next (ActB +20),
  float next_way = 0;                        // and the way he is asked to go (+56)
  int32_t dribbles_how = 0;                  // ActB +69 (open)
  int32_t last_order = 25;                   // ActB +72: the work that he was asked for last; it counts also when no kick comes of it (probable)
  int32_t would_kick = 25, would_kick_to = kNobodyInShape;   // ActB +5036 and +5060: what he would do with the ball, and for whom
  int32_t kicks_how = 4, kicks_for = kNobodyInShape;         // ActB +5268 and +5264: the pass that he has been ordered, 0 short, 1 long, 2 a cross, 3 a through pass; 4: none
  int32_t awareness_listed = 40;             // ability 20
  bool good_header_listed = false;           // skill 6 (probable)
  int32_t weak_foot = 1;                     // ability 38, as he is now
  int32_t foot = 0;                          // and 52
  bool always_overlaps = false;              // the original makes an exception for one player, by his number in the roster (1624)
};

// Everything is as it was published in the frame before, if nothing else is said.
struct RunSight {
  const CloserSight* closer = nullptr;
  const TeamOrders* before = nullptr;        // what the men had to do
  std::array<RunMan, kShapeMen> men;
  std::array<RunMan, kShapeMen> others;      // the other side: the original asks for the plans of whoever is at the ball, on whichever side he is
  int32_t ball_man_free_at = 0;              // ActionState +36 of WalkSight::at_ball: the frame of his action in which he can do something else (probable),
  bool ball_man_goes_on = false;             // and +8 bit 26 (open)
  std::array<bool, kShapeMen> into_box_before{};   // he has a part in the first of the team's plays, and somebody else leads it (0x140A41B30, 0x140A41B80)
  std::span<const FreeRoom> rooms;
  std::array<std::array<float, kPlayersOnPitch>, 2> from_touch_line{};   // how far each of them is from the touch line at +z, and from the one at -z; the match measures it every fourth frame
  int32_t touch_56 = 0;                      // +56 of the last touch (open)
  Vec3 touch_place;                          // where the ball was touched last
  int32_t sent_to_goal = kNobodyInShape;     // `at_goal`, as it was
  int32_t idea_side = 3;                     // +47140: the third of the pitch of one of the team's plays, 0 to 2; 3: none (open)
  int32_t sent_forward = kNobodyInShape;     // the full back whom an instruction or a play sends forward, 0 to 21 (0x140A62360)
  int32_t their_ball_zone = 0;               // ShapeSight::ball_zone of the other team
  bool full_backs_wait = false;              // +46815 (open)
  int32_t chance_to_attack = 1;              // +42248: 0 without the ball, 1, or 2 when there is a good moment to go forward (open: PH-21)
  bool early_before = false;                 // the team crosses early (+46816)
  // Of this frame.
  const TeamShape* shape = nullptr;
  bool has_ball = false, needs_goals = false;
  int32_t idea_side_now = 3;                 // as `idea_side`
  bool overlaps_end = false;                 // +46838 (open)
  int32_t attack_level = 2;
  int32_t first_at_ball = kNobodyInShape;    // ShapeSight::nearest_to_ball
  std::array<int32_t, kShapeMen> kinds{};    // WalkMan::kind
  std::array<int32_t, kShapeMen> given{};    // +46964: a task that one of the team's plays gives him (probable)
  std::array<float, kShapeMen> worth{};      // of the place to which a run leads (the list +49248)
  std::array<bool, kShapeMen> into_box{};
  std::array<bool, kShapeMen> may_join{};    // +47288: he may go into the box although his role does not (open)
  std::array<bool, kShapeMen> keeps_out{};   // +49448 (open)
  struct {
    int32_t player = kNobodyInShape;         // +47316, +47324 and +47336: somebody whom a play sends to a place beside the goal
    Vec3 place;
  } at_goal;
};

// What is kept from one time to the next. Part of the match state: plain values, no padding.
struct RunMemory {
  int32_t leader = kNobodyInShape, level = -1;     // for whom, and for which attack level, `overlaps` was settled
  int32_t overlaps = 0;                            // how many men may go past him on the outside
  std::array<int32_t, kShapeMen> rests{};          // times until a man who has run may run again
  std::array<int32_t, kShapeMen> pulled{};         // and until he may pull away again
};
static_assert(std::is_trivially_copyable_v<RunMemory>);

// The place for which a man runs when a cross comes (ManOrders::next_648).
struct CrossPost {
  static constexpr int32_t near = 0, far = 2, behind = 5, beside_goal = 6, edge = 7;
};

// One time of it. The team does it in every second frame.
void choose_runs(const RunSight& sight, RunMemory& memory, TeamOrders& orders);

}  // namespace pes::match
