// A player takes the ball that comes to him, from the beginning of the movement until he goes on: he is drawn to the place of the touch, may still take
// another movement for it, touches the ball, and leaves for a dribble or a run as soon as he wants to and the movement lets him. One call per frame, like
// `dribble`. Which movement he takes is decided before (choose_trap); what the touch does to the ball is solved in trap_touch.h.
// Source: PES2021.exe 1.01.00, the action 0x1425E1ED0: begin 0x140795A40 with 0x140795AB0 and 0x14079C2D0, step 0x140797CD0, turn of the body 0x14079CB50,
// touch 0x14079DD40, going on 0x140796CE0, leaving 0x14079E5C0 and 0x1407995D0, end 0x140797C90.
// fidelity: the rules are ported one by one and compared with the original in play (docs/me/slice-b.md, B7). Not included: other kinds of traps than the usual
// one, what only arms, look and foot placement show.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "match/kick_solver.h"
#include "match/player_dribble.h"
#include "match/trap_choice.h"

namespace pes::match {

// Numbered as in the original; 4 and 6 to 9 belong to kinds of traps that are not ported.
enum class TrapStep : uint8_t { entering = 0, may_look_again = 1, to_touch = 2, going_on = 3, after_bad_touch = 5 };

// What a player who takes the ball keeps from frame to frame.
struct TrapMemory {
  // The movement, as it was chosen (TrapChoice).
  int32_t kind = 0, row = TrapChoice::kNoRow, column = TrapChoice::kNoColumn, skipped = 0, contact = 10;
  int32_t pace = 0, pace_after = 0, asked_after = 0, height = 0;
  BallComes comes = BallComes::unknown;
  float facing = 0;            // at the start
  float turn = 0, wanted_turn = 0, aim = 0;
  float play_speed = 1.0f;
  float way_after = 0;
  Vec3 step;                   // at the touch
  Vec3 place;                  // if `placed`
  // The rest.
  float turns_from = 0;        // the turn counts from this direction; differs from `facing` only after another look
  float touch_way = 0;         // both together: his front at the touch, without what the clip turns him
  float aim_at_begin = 0;
  float kept = 1.0f;           // 1 less what the touch has cost him
  Vec3 mistake;                // of the ball's velocity after the touch, seen along its way: x to the side, y up
  Vec3 pushed;                 // how far others have pushed him from his way until the touch
  int32_t looks_left = 0;      // frames in which he may still take another movement
  int32_t spins_at = 0;        // match frame of the clip from which the body turns; 0: it does already
  TrapStep step_now = TrapStep::entering, step_before = TrapStep::entering;
  uint8_t left = false, runs_on = false, from_below = false, from_above = false, placed = false, stops = false, steady = false;
  uint8_t touches = true;      // the movement has a touch (TrapChoice::may_juggle, but for clip 3298)
  uint8_t looks_again = true;  // he may take another movement before the touch; from the request with which it began (+29),
  uint8_t undecided = false;   // and so this: he neither goes anywhere nor stops (+33)
  uint8_t bad_touch = false;   // the ball has got away from him to the side
  uint8_t leads_foot = false;  // to the ball, as soon as the clip lets him
  std::array<uint8_t, 2> unused{};  // no padding: part of the match state
};
static_assert(std::is_trivially_copyable_v<TrapMemory>);
static_assert(sizeof(TrapMemory) == 12 * sizeof(int32_t) + 10 * sizeof(float) + 4 * sizeof(Vec3) + 16);

struct TouchAround;

// Beside the view of the trap: how he would dribble on, and what he is asked to do.
struct TrapAround {
  const TrapView& view;
  const DribbleSituation& dribbling;
  DribbleMemory& dribble;        // as his last dribble left it: the original reads it, too. The movement he takes writes what is one value there for all actions
  const DribbleOrder& next;
  const TrapOrder& order;        // of this frame's request
  const TouchAround* touch = nullptr;  // what his touch needs (trap_touch.h); nothing: a check that tells the outcome itself
};

struct TrapResult : BodyOrder {
  bool missing = false;                  // the original does something here that is not ported
  bool touches = false;                  // the movement comes to its touch: from now on a part of him takes the ball that it meets,
  bool meets = false;                    // or the ball is drawn to him in this very frame when it is near enough. One frame later unless he plays it with a foot
  std::optional<KickRecord> kick;        // what he does to it then
  std::optional<int32_t> leaves_for;     // the action that takes over; a dribble begins in the same frame
  std::optional<int32_t> speed_class;    // MoveSituation::speed_class for it
  std::optional<float> way;              // PlayerMovement::way
  std::optional<int32_t> touch;          // number of the next touch from now on, when a movement begins
};

// The movement he has decided for; the next frame begins it.
void take_trap(const TrapChoice& choice, TrapMemory& memory);
TrapResult trap_frame(TrapMemory& memory, const PlayerMovement& motion, const TrapAround& around, MatchRandom& random);
// The ball has taken his touch; `last`: of his movement. 0x140797C2E
void finish_touch(TrapMemory& memory, bool last);
// Whether the trap lets go of him for this action: not shortly before the touch, and afterwards when the movement may be left. 0x1407995D0
bool may_leave_trap(const TrapMemory& memory, int32_t action, const PlayerMovement& motion, const TrapView& view);
// The class of his speed for the action that takes over (MoveSituation::speed_class). 0x14079D4B0
int32_t speed_class_after(const TrapMemory& memory, const PlayerMovement& motion, const TrapView& view);

}  // namespace pes::match
