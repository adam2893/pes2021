// A player does a skill move, from the beginning of the movement until he goes on: he is drawn to the ball, plays it as often as the movement has touches,
// may go over from one step-over into the next or out of it to a side, and leaves for a dribble as soon as he wants to and the movement lets him. One call
// per frame, like `dribble`. Which movement he takes is decided before (choose_skill); what a touch does to the ball is solved outside.
// Source: PES2021.exe 1.01.00, the action 0x1425E2728: step 0x1407D79A0 with 0x1407E0970, 0x1407D2630, 0x1407D3E30, 0x1407D29A0, 0x1407D4D00, the touches
// 0x1407DFAC0, 0x1407DF840, 0x1407DF5E0, 0x1406EF970, the kick 0x1407D74A0, the end 0x1407D7860, leaving 0x1407DCAE0.
// fidelity: the rules are ported one by one; docs/me/slice-b.md, B8, says how far they are compared with the original in play. Not included: the action 5, into
// which the tricks 133 to 144 lead when they turn him (commands 36 to 40; he dribbles on instead, and `missing` says so), a mode of
// the match without chance in the touches, statistics, and what only look and foot placement show.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "match/kick_solver.h"
#include "match/player_dribble.h"
#include "match/skill_choice.h"

namespace pes::match {

// Numbered as in the original; names from the use.
enum class SkillStep : uint8_t { entering = 0, on_the_spot = 1, moving = 2, on_a_turn = 3, out_of_steps = 4 };

// What a player in a skill move keeps from frame to frame.
struct SkillMemory {
  // The movement, as it was chosen (SkillChoice).
  int32_t trick = kNoTrick, number = kNoTrick;
  SkillPace pace = SkillPace::standing;
  int32_t row = kNoTrickRow, column = 0, skipped = 0, clip = -1;
  float turn = 0, aim = 0;
  // The rest.
  float play_speed = 1.0f;
  float strength = 0.5f;       // that was asked for
  float touch_facing = 0;      // his front at the touch, without what the clip turns him until then
  float facing_after = 0;      // and with it
  int32_t turns_at = -1;       // match frame of the clip after which the body turns on to `facing_after`; -1: it turns in one go
  SkillDraw draw;
  SkillStep step = SkillStep::entering, step_before = SkillStep::entering;
  uint8_t repeats = 0;         // step-overs that he has added
  uint8_t mirrored = false;    // the clip
  uint8_t has_ball = false;    // he has not lost it since he began
  uint8_t took_over = false;   // it was not his when he began
  std::array<uint8_t, 2> unused{};  // no padding: part of the match state
};
static_assert(std::is_trivially_copyable_v<SkillMemory>);
static_assert(sizeof(SkillMemory) == 8 * sizeof(int32_t) + 6 * sizeof(float) + sizeof(SkillDraw) + 8);

// Beside the view of the choice: how he would dribble on, and what he is asked to do.
struct SkillAround {
  const SkillView& view;
  const DribbleSituation& dribbling;
  const DribbleOrder& next;
  bool asked_again = false;    // the next skill move is ordered already
};

struct SkillResult : BodyOrder {
  bool missing = false;                  // the original does something here that is not ported
  bool touches = false;                  // the movement comes to a touch in this frame,
  bool meets = false;                    // and it counts (DribbleResult::meets)
  std::optional<KickRecord> kick;        // what it does to the ball, for skill_kick
  std::optional<int32_t> leaves_for;     // the action that takes over; a dribble begins in the same frame, also the one by the table (kTableDribble)
  std::optional<float> way;              // PlayerMovement::way
  std::optional<int32_t> touch;          // number of the next touch from now on
};

// The movement he has decided for; the next frame begins it. `strength`: SkillOrder::strength.
void take_skill(const SkillChoice& choice, float strength, SkillMemory& memory);
// `last`: what his last dribble left. The original keeps some of it in the same place as the skill move does: they change.
SkillResult skill_frame(SkillMemory& memory, DribbleMemory& last, const PlayerMovement& motion, const SkillAround& around, MatchRandom& random);

// Whether the skill move lets go of him for this action. 0x1407DCAE0
bool may_leave_skill(const SkillMemory& memory, int32_t action, const PlayerMovement& motion, const MoveSituation& situation);
// The class of his speed for the action that takes over (MoveSituation::speed_class). 0x1407D7860
int32_t speed_class_after(const SkillMemory& memory);

// The touch as the ball takes it: `planned` is SkillResult::kick, to be solved like every kick (solve_kick). `place` is the player's at the touch, `ball_way`
// the direction the ball comes in. 0x1407D74A0
KickRecord skill_kick(const KickRecord& planned, int32_t player, const Vec3& place, const BallPath& ball, float ball_way, float rate);
// Some movements go straight into a ball that somebody else touched last. A fast one then keeps part of its way, jumps up and takes spin; good tight
// possession helps. True: it was much too fast for him, and the touch counts as a bad one (0x1407D6DA0).
bool meet_foreign_ball(Kick& kick, const SkillView& view, const PlayerMovement& motion, float clip_speed, int32_t trick, float way_before_step,
                       int32_t last_toucher, MatchRandom& random);

}  // namespace pes::match
