// The tasks that a team gives its men, in the original's numbers, and which of them goes before another.
// Source: PES2021.exe 1.01.00, 0x140A40050, 0x140A40110, 0x140A40000 (the order), 0x140A42940, 0x140A40820, 0x140A40200, 0x140A85AA0 (giving and taking). The names of the tasks are probable.
// fidelity: exact against the original functions (marking_live.py).
#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

#include "match/walk_sight.h"

namespace pes::match {

struct Task {
  static constexpr int32_t none = 0, base = 1, waits = 17, offers_himself = 34, supports_throw = 35, pass_and_go = 36, overlaps = 39, covers = 50, delays = 51, presses = 52, marks = 54, to_ball = 58,
                           guards_goal = 60, shuts_out = 61, in_wall = 109;
};
// 0 to 5; the lowest goes before all others. `man`: whose present task is `present`.
int32_t rank_of(int32_t task, int32_t present, const WalkMan& man);
// A man gives up his present task for this one.
bool outranks(int32_t task, int32_t present, const WalkMan& man);

// How a task is to be done, which the team settles with it: the original's 32 bytes at +652. The known ones are members of WalkMan: `hurries` is byte 4, `at_once` 16, `watches_less` 19, `curves` 24,
// `to_ball_side` 28.
using TaskManner = std::array<uint8_t, 32>;
TaskManner manner_of(int32_t task);

// What a team has told one of its men. Part of the match state: plain values, no padding.
struct ManOrders {
  struct Entry { int32_t task = 0, since = 0, until = 0; };
  int32_t task = Task::none;
  std::array<Entry, 4> written;              // his last tasks with the frames in which they began and were last written down,
  int32_t newest = 0;                        // and which of these is the last one
  Vec3 place;                                // where he is to go with it
  int32_t next_task = Task::none;            // what he does after that,
  Vec3 next_place;                           // where,
  int32_t next_648 = 0;                      // and +648 (open)
  TaskManner manner{};

  void give(int32_t task, int32_t frame);
  void clear(int32_t frame);
};
static_assert(std::is_trivially_copyable_v<ManOrders> && sizeof(ManOrders) == 30 * sizeof(int32_t));
using TeamOrders = std::array<ManOrders, kShapeMen>;

}  // namespace pes::match
