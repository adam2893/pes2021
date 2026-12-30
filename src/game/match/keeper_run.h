// The saving run: a goalkeeper sees that a ball will come over his line and runs to where he can meet it. Where to, when his save has to begin, which one it will probably be, and how he runs.
// Source: PES2021.exe 1.01.00, 0x14210AAD0 (the plan) with 0x14210BE70 (the ball comes to him) and 0x14210B890 (it flies over him, he goes back); KeeperSavingMove: 0x1409E77E0 (where he runs now),
// 0x1409E80F0 (how fast), 0x1409E75E0 (what he looks at), 0x1409E7EF0 (he eases off).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations and made-up answers (keeper_run_check.py).
#pragma once

#include <cstdint>

#include "match/keeper_mind.h"
#include "match/keeper_place.h"
#include "match/match_board.h"
#include "match/save_judge.h"

namespace pes::match {

struct KeeperRunView {
  const MatchBoard& board;
  int32_t player = 0;
  float attack_side = 1;           // as KeeperSight's
  WayPlan way;                     // that he is on
  Vec3 looks_at;                   // MoveOrder::look_at that he was asked for last
  Vec3 meets;                      // BallPlan::at as he found it when he last looked, whatever he goes by since then,
  int32_t soon = 0;                // and BallPlan::soon
  struct {
    int32_t kind = 0, frame = 0, restart = 0;   // KeeperMindView::touch
  } touch;                         // the last one of the match
  bool dips = false;               // shot_dips()
  bool no_steps = false;           // as StepSituation
};

class KeeperQuestions {
 public:
  virtual ~KeeperQuestions() = default;
  // Match frames that he needs to a place at a pace from 0 to 4; 0 when no time is known. time_to_reach
  virtual int32_t frames_to(const Vec3& place, int32_t pace, bool stops, bool looks_elsewhere) = 0;
  virtual bool others_first() = 0;                                                             // save_judge.h
};
// What he asks while he plans.
class KeeperRunQuestions : public KeeperQuestions {
 public:
  virtual SavePlan::Catch catches_now(int32_t last) = 0;                                       // judge_saves, once a frame
  virtual LaterCatch catches(const SaveFrom& from, int32_t waits, int32_t last) = 0;           // judge_later_*
  virtual SaveChance punches(const SaveFrom& from, int32_t waits, int32_t last) = 0;
  virtual SaveChance parries(const SaveFrom& from, int32_t waits, int32_t last) = 0;
};
void plan_saving_run(const KeeperRunView& v, KeeperRunQuestions& ask, SavingRun& run);

// What he asks his body for on it. `lets_past`: he has seen the ball go past the place where he is and stays at his line; kept while this is his work, false when it begins.
KeeperPlaceOrder saving_run(const KeeperRunView& v, const SavingRun& run, int32_t& lets_past);
bool run_eases_off(const Vec3& place, const Vec3& target);

}  // namespace pes::match
