// He has left his place for the ball: where he goes to meet it, when he rather lets it come (before him, a hand's breadth beside its way, or at the edge of his area), round which bend, how fast, and
// what he looks at.
// Source: PES2021.exe 1.01.00, KeeperPress: 0x1409D4300 with 0x1409D2010 (where) and 0x1409D16A0, 0x140A6D560, 0x1409D36B0 (the bend), 0x1409D45E0 (how fast), 0x1409D1860 (what he looks at),
// 0x1409D42D0.
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations and made-up times of arrival (keeper_press_check.py). Not included: a gesture of his hands.
#pragma once

#include <cstdint>

#include "match/keeper_place.h"
#include "match/keeper_run.h"

namespace pes::match {

// What he keeps from frame to frame. A new run begins with stage 0 and leaves the rest as it is, like the original. Part of the match state: plain values, no padding.
struct KeeperPressMemory {
  int32_t stage = 0;                         // 0 he sets off, or has to go elsewhere than he meant to; else 1
  Vec3 target;                               // where he went last
  int32_t waits = false;                     // he can be there before the ball, so he lets it come
  int32_t at_edge = false;                   // to the edge of his area
  int32_t beside = false;                    // to where his hands reach it from beside its way,
  Vec3 beside_ball;                          // and the ball is here then
  int32_t down = 0;                          // of a high ball: frames until he can reach it,
  int32_t has_time = false;                  // and he is there long before
  Vec3 on_line;                              // the point nearest to him on the line from where the ball is played next to his goal
};
static_assert(sizeof(KeeperPressMemory) == 6 * sizeof(int32_t) + 3 * sizeof(Vec3));

struct KeeperPressView {
  const KeeperPlaceView& place;              // the board, he, and what he was asked for last
  Vec3 meets;                                // as KeeperRunView's
  bool steered = false;                      // a user moves him
  bool comes_at_once = false;                // as KeeperMindView's
  bool may_pick_up = true;                   // HandsAllowed::picks_up
  int32_t reaction = 0;                      // frames before he may react
  int32_t gets_up = 0;                       // the frame of his present movement from which another may follow it; 0: none
};

struct KeeperPressOrder : KeeperPlaceOrder {
  bool early_turn = false;                   // MoveOrder::early_turn
  bool lets_come = false;                    // SaveJudgeView::lets_come of the next frame
};
KeeperPressOrder press_ball(const KeeperPressView& v, KeeperQuestions& ask, KeeperPressMemory& m);

}  // namespace pes::match
