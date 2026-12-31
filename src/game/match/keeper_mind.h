// What a goalkeeper decides in a frame: whether the ball is worth a save, a run for a save, coming out or only getting ready. Which save it is comes from save_decision.h.
// Source: PES2021.exe 1.01.00, 0x142104C90, with 0x140509E10 and 0x140590AE0 (a shot that dips before him) and 0x140509D30 (what he does at once).
// fidelity: exact against the original function run in the emulation oracle, with made-up situations and made-up answers (keeper_mind_check.py).
#pragma once

#include <cstdint>

#include "match/save_decision.h"

namespace pes::match {

// The plan of a run for a save (keeper_run.h). Part of the match state: plain values, no padding.
struct SavingRun {
  int32_t begun = false;                     // he runs, and his save does not begin yet
  int32_t valid = false;                     // there is a plan that still holds
  Vec3 meets;                                // where he would meet the ball with `then`,
  Vec3 to;                                   // and the place he runs to for it
  float waits = 0;                           // until his save has to begin, in forty-eighths of a second
  int32_t stage = 0;                         // 1 the ball comes to him, 2 he has time, 3 he has to hurry, 5 it is far off
  int32_t then = 0;                          // the save that he could make from there, KeeperTask; 0: none found. Stays from one plan to the next
  int32_t again = 0;                         // while a shot dips: frames until he plans anew
  int32_t touch_frame = 0;                   // of the touch that the plan is about
};
static_assert(sizeof(SavingRun) == 6 * sizeof(int32_t) + sizeof(float) + 2 * sizeof(Vec3));

// What he keeps of his decisions from frame to frame.
struct KeeperMemory {
  SavingRun run;
  int32_t one_height = 0;                    // SaveJudgeView::Marks
  int32_t only_low = false, only_high = false;   // of this frame
  int32_t holds_line = false;                // of this frame
  int32_t comes_out = false;                 // he has left his place for the ball (keeper_out.h),
  int32_t rival = kNoPlayer;                 // and this opponent was the first at it when he last thought of that
};

struct KeeperMindView {
  const SaveDecisionView& asks;              // the board, he, his reaction, the user, what the laws let him do
  struct {
    int32_t kind = 0, side = 2, frame = 0, restart = 0;   // of the match, the original's numbers. Kinds 1 to 3 are passes, 4 a clearance, 5 a shot
    int32_t meant_for = kNoPlayer;           // whom a pass is to reach
    uint32_t marks = 0;                      // of a shot; meanings not established
    Vec3 place;
    bool his = false;                        // he made it
  } touch;                                   // the last one
  int32_t stands = 0;                        // MoveOrder::style that he was asked for the last time: 4 bent low, 5 and 6 upright (probable: he then looks out for low or for high balls)
  int32_t restarts = 0;                      // kind of the restart that the match is at: 5, 6 a penalty
  int32_t taker = kNoPlayer;
  bool no_steps = false;                     // as StepSituation
  bool comes_at_once = false;                // byte 242 of his side's data: he goes for the ball without a thought. Meaning not established
  bool busy = false;                         // the frame after a save has ended: what he does next he decides in the one after
  bool keeps_goal = true;                    // goalkeeper is one of the positions that he can play
  int32_t ability_22 = 40;                   // 40 to 99; which it is is not established
  float trunk_facing = 0;
  float attack_side = 1;                     // 1 or -1, as KeeperSight's
};

// What he asks while he decides.
class KeeperPlans {
 public:
  virtual ~KeeperPlans() = default;
  virtual void choose(KeeperDecision& d) = 0;                         // decide_save
  virtual bool others_first() = 0;                                    // save_judge.h
  virtual void plan_run(SavingRun& run) = 0;                          // 0x14210AAD0
  virtual void comes_out(KeeperDecision& d, KeeperMemory& m) = 0;     // 0x142115100
  virtual void at_penalty(KeeperDecision& d) = 0;                     // 0x142114940
};

// A shot whose record marks it as one that bounces before him, 0x140509E10; and also one that will by its flight, 0x140590AE0.
bool marked_to_dip(const KeeperMindView& v);
bool shot_dips(const KeeperMindView& v);
bool dips_before(const MatchBoard& board, int32_t player, const Vec3& from);   // by the flight alone
// Done in the frame of the decision, whether he may react or not. 0x140509D30
bool does_at_once(const KeeperMindView& v, KeeperTask task);

// He has to be without the ball. `d` is empty before; `d.task` afterwards is what he does, none: what his side's tactics say.
void decide_keeper(const KeeperMindView& v, KeeperPlans& plans, KeeperMemory& m, KeeperDecision& d);

}  // namespace pes::match
