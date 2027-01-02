// The way of a player whom no user moves: laid when his decision names another target, kept while he is on it, and ended as soon as he would come to rest at its end.
// Source: PES2021.exe 1.01.00, 0x142106110 (the part without a user), 0x140A76440, 0x140A75C40, 0x140A76920; for a way with a bend 0x140A75030, 0x140A750A0, 0x140A94DA0, 0x140A94950, 0x140A94460, 0x140A94540;
// 0x1421066D0 with 0x1406B8E40 (stop_offset).
// fidelity: exact against the original functions run in the emulation oracle (way_plan_check.py). Not included: the memory of a way that has just ended (byte 336 of the action's record; set
// for one field player in two of the five states looked at, never for a goalkeeper), and a player whose movement is taken over by the finer search for his next steps (0x1407028A0; not seen).
#pragma once

#include <array>
#include <cstdint>

#include "match/player_body.h"
#include "match/player_move.h"

namespace pes::match {

inline constexpr std::array<float, 5> kPaceKmh{0.0f, 5.0f, 11.0f, 16.0f, 28.0f};   // what the paces of a way ask for

// Part of the match state: plain values, no padding.
struct WayPlan {
  int32_t corners = 0;                       // 0: he is on no way
  std::array<Vec3, 3> corner;                // the first is where it was laid, the last where it ends
  int32_t at = 0;                            // which point of the way he goes to now (way_points)
  Vec3 end;                                  // where it ends; also after it has
  int32_t pace = 0;                          // 0 to 4, that he was asked for on it
  int32_t watches = false;                   // and that with his eyes on something else
  float arrives_by = -1;                     // the direction in which he comes to its end, 0 to 360; below 0: that of its last part

  int32_t pace_now() const { return corners == 0 ? 0 : pace; }
  bool watching() const { return corners != 0 && watches != 0; }
};
static_assert(sizeof(WayPlan) == 5 * sizeof(int32_t) + 4 * sizeof(Vec3));

struct WayPoints {
  std::array<Vec3, 20> point;
  int32_t count = 0;
};
// The points that lead along a way. A bend is rounded where the way is long.
WayPoints way_points(const WayPlan& way);

// Who is sent.
struct WayWalker {
  Vec3 place, expected;                      // his step to come (expected_step)
  Vec3 stops;                                // how far he still gets when he stops now (stop_offset)
  int32_t action = 2, before = 2;            // kinds of what he does and did
  int32_t work = 0;                          // his work so far, the original's numbers
  int32_t style = 0, asked = 2;              // MoveOrder::style and the kind of action that he was asked for last (the second probable)
  float rate = 54.0f;
};
struct WayWish {
  int32_t work = 0;                          // that he is sent for
  int32_t action = 2;                        // the kind of it: 2 runs, 3 watches while he goes; of those that do not leave him on his feet he stays where he is
  Vec3 target;
  int32_t pace = 3;
  int32_t sharp = 1;                         // MoveOrder::early_turn; with 0 he goes to the very end instead of coming to rest there
  int32_t corners = 0;                       // a way with a bend: 2 or 3 points, beginning with his place
  std::array<Vec3, 3> corner;
  float arrives_by = -1;                     // WayPlan::arrives_by
};
void plan_way(WayPlan& way, const WayWalker& he, const WayWish& wish);
// Where he is to go in this frame.
Vec3 next_point(const WayPlan& way);

// Metres from his place to where he would come to rest.
Vec3 stop_offset(const PlayerMovement& motion, const PlayerBody& body, const WayPlan& way, const Vec3& expected, int32_t action, float rate);

}  // namespace pes::match
