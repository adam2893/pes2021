// Which save a goalkeeper chooses, or what else he does about a ball that comes near his goal. He asks what is possible in an order that depends on who has the ball,
// and takes the first way that suits.
// Source: PES2021.exe 1.01.00, 0x142112A50, 0x142113390 (somebody has the ball), 0x1421139A0 (nobody has it).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations and made-up answers (save_decision_check.py).
#pragma once

#include <cstdint>
#include <optional>

#include "match/match_board.h"
#include "match/save_judge.h"

namespace pes::match {

// What a goalkeeper has decided to do; the original's numbers and names of its behaviours.
enum class KeeperTask : int32_t {
  none = 0, has_ball = 3, gets_pass = 5, waits = 17, clears = 21, presses_outside = 52, presses = 62, keeps_place = 63, punts = 64, throws = 65, throws_into_space = 66, catches = 67, punches = 68, deflects = 70, blocks = 71, blocks_late = 72, tackles = 73,
  scoops_out = 74, snaps_under = 75, makeshift = 76, saving_move = 77, after_catch = 78, drops_ball = 79, sees_off = 80, saves_penalty = 83, ready = 85, picks_up = 87
};

struct LateBlock {
  Vec3 at;
  int32_t late_free = false, other_close = false;   // as SaveOrder
};

// The ways to deal with the ball besides those of the look along its flight, each a question of its own. He asks only as far as he has to, and in one frame always gets the same answer.
class SaveWays {
 public:
  using Way = SaveChance;
  using Later = LaterCatch;
  struct Snap : Way { int32_t reach = 0; };              // SaveClass::reach
  struct Late : Way { bool close = false; LateBlock block; };
  struct Timing { KeeperTask suits = KeeperTask::none; int32_t waits = 0; };   // catches, punches or deflects; match frames after which he could do better, 0: none
  struct Clearance { bool can = false; bool ahead_of_other = false; };         // meaning of the second probable

  virtual ~SaveWays() = default;
  // judge_saves; the first question of a frame settles `last` and `thorough` for all of it.
  virtual const SavePlan& plan(int32_t last, bool thorough) = 0;
  virtual bool planned() const = 0;                        // has that been asked in this frame
  virtual Later later_catch(int32_t waits, int32_t last, bool thorough) = 0;   // a catch once he has moved on for these frames
  virtual bool catches_fast(int32_t frame) = 0;            // he takes a ball at 60 to 80 km/h at once although it is not at his body
  virtual bool keeps_hold(int32_t frame) = 0;              // nobody is so near that he had better not try to hold it
  virtual Timing timing(int32_t frame) = 0;                // which save suits the speed of the ball there
  virtual Snap snaps(bool passes) = 0;                     // passes: the ball goes past the goal
  virtual Way scoops_loose() = 0;                          // no frame when he cannot
  virtual Way tackles() = 0;
  virtual bool blocks() = 0;
  virtual Late blocks_late() = 0;
  virtual Clearance clears(int32_t last) = 0;
  virtual bool makeshift(int32_t last) = 0;
  virtual bool sees_off(bool late, int32_t frame) = 0;     // walks beside the ball until it is out
  virtual bool picks_up() = 0;
  virtual bool has_it_there(float way) = 0;                // a penalty: he gets to the ball if he throws himself this way along his line, 0 or 180 degrees
};

// His decision, and what he remembers of it for the next frames. A new decision writes only what belongs to it.
struct KeeperDecision {
  KeeperTask task = KeeperTask::none;
  int32_t frame = 0;                         // SaveWays::Way::frame of the way he has chosen
  int32_t close = false, other_close = false;   // as SaveOrder; `close` of a clearance: SaveWays::Clearance::ahead_of_other
  int32_t loose = false;                     // he scoops up a ball that an opponent has
  int32_t hurried = false;                   // he goes on with the kick or slide that he has begun although another comes to the ball
  int32_t beaten = false;                    // somebody else gets there first,
  int32_t beaten_from = 0;                   // in this frame
  LateBlock late;
  int32_t slows = 0;                         // match frames; meaning not established
  int32_t caught_fast = false;               // SaveWays::catches_fast, of this frame
  int32_t weighed = false;                   // meaning not established: he had more than one way to choose from
};

struct SaveDecisionView {
  const MatchBoard& board;
  int32_t player = 0;                        // he
  int32_t asked_action = 0;                  // kind of the action that he was asked for the last time
  int32_t kept_work = 0;                     // of an order that he has not begun to carry out yet; 0: none
  int32_t meant_for = kNoPlayer;             // whom the last touch was to reach, if it was a pass
  float own_kmh = 0;                         // his expected step
  float from_ball_squared = 0;               // square metres
  int32_t reaction = 0;                      // match frames before he may react
  bool may_handle = true;                    // the laws let him use his hands: no team-mate has passed to him, and he has not just let go of the ball
  bool may_pick_up = true;                   // and the ball is in his penalty area
  bool user = false;                         // a user has him
  bool steered = false;                      // and moves him now
  bool bound = false;                        // by an order of the user that goes before (kinds 15 and 59)
  bool lets_come = false;                    // SaveJudgeView::lets_come
};

// When the ball crosses his goal line, a little before it near a post or beside the goal; none: it does not.
std::optional<int32_t> crosses_line(const MatchBoard& b);
// What becomes of `d` in this frame. `d.task` is what he has decided so far: none, presses or saving_move leave the choice open.
void decide_save(const SaveDecisionView& v, SaveWays& ways, KeeperDecision& d);

}  // namespace pes::match
