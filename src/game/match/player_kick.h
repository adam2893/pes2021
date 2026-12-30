// A player's kick from the command to the end of its movement: he looks for a movement that meets the ball, runs up to it, may still follow a changed
// command, is drawn to the place where his foot meets the ball, and afterwards goes on or steps into his next way. One call per frame, like `dribble`.
// The touch itself, and what it does to the ball, is solved outside (kick_choice.h).
// Source: PES2021.exe 1.01.00, the action 0x1425E2358: looking 0x140724CC0, the plan 0x14071DD80, begin 0x1407266B0, step 0x140719F20 (start 0x14071AB70,
// run-up 0x14071A250, going on 0x14071B350, stepping on 0x1406DEED0 and 0x1406DE380), a changed command 0x1407253D0, the way to the ball 0x140727230,
// leaving 0x140724820 and 0x14071CAC0, end 0x140719BB0.
// fidelity: the rules are ported one by one and compared with the original in play (docs/me/slice-b.md, B6). Opponents who spoil it:
// kick_break.h. Not included: getting in the way of an opponent's kick, the height of the body in jumps, what only arms, look and foot placement show.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "match/kick_clips.h"
#include "match/shot.h"

namespace pes::match {

// 1 to 11 are the wishes of KickWish: the movement for that wish plays.
enum class KickStep : uint8_t {
  entering = 0,
  knuckle_shot = 12, rising_shot = 13, past_keeper = 14,  // manners of a shot, drawn when it begins (names probable)
  broken_off = 15,   // also: out of balance after a badly met ball (KickFrame::stumble)
  running_up = 16,
  stepping_on = 17,   // the ball is gone, the first step of his next way
  changed = 18,       // another movement has just replaced the one before
  looking_again = 19  // within one frame: the run-up is over
};
constexpr KickStep step_of(KickWish wish) { return static_cast<KickStep>(wish); }

struct KickPlan {
  Vec3 place;               // where he stands at the touch
  Vec3 step_after;          // his step then, metres per frame
  float facing = 0;         // then
  float play_speed = 1.0f;
  float skipped = 0;        // seconds of the clip's beginning
  int32_t frames = 0;       // of the match until the touch, without the run-up
  uint8_t second_touch = false, steady = false, nearly = false, mirrored = false;  // as in KickFit; nearly: the movement does not quite reach the ball
};

// What a kicking player keeps from frame to frame.
struct KickMemory {
  KickPlan plan;
  KickCommand command;            // as accepted last
  int32_t aim_kind = 0;
  Vec3 aim;                       // where the kick goes
  KickStep step = KickStep::entering, step_before = KickStep::entering, next = KickStep::entering;  // next: after the run-up
  uint8_t in_run = false;         // the movement: one out of a run
  int16_t type = -1;              // -1: none
  int8_t height = -1, column = -1;
  float look_turn = 0;
  int32_t run_up_clip = 4389, run_up_frames = 0;
  float run_up_facing = 0;
  float run_up_seconds = 0;
  int32_t first_frame = 0, looked_in = -1, begun_in = 0;  // match frames
  float power_before = 0;         // of the command in the frame before
  float power_taken = 0;          // while he runs up
  float most_power = 0;           // of a command that nobody helps with
  int32_t frames_final = 0;       // of the run-up, since the power has stopped rising
  uint8_t changes = 0, since_change = 0;  // how often the movement was replaced; frames since then
  uint8_t replaces_kick = false;  // this kick takes over from another one
  uint8_t was_replaced = false;
  uint8_t enters = true;          // no run-up before
  std::array<uint8_t, 3> unused{};  // no padding
  float direction = 0;            // from the ball to the aim
  float facing_before = 0;        // when the kick began
  Vec3 run;                       // his step then
  float stance = 720.0f;          // Kicker::stance
  float turned_from = 0, turned_share = 0;  // Kicker
};
static_assert(std::is_trivially_copyable_v<KickMemory>);
static_assert(sizeof(KickPlan) == 2 * sizeof(Vec3) + 5 * sizeof(float));
static_assert(sizeof(KickMemory) == sizeof(KickPlan) + sizeof(KickCommand) + 2 * sizeof(Vec3) + 22 * sizeof(float));

// Beside the view of the kick: the clip that plays, and where he is to go next.
struct KickSpoilers;   // kick_break.h
struct KickAround {
  const KickView& view;
  const MoveOrder& next;
  int32_t work = 0;                      // number of the task that comes with `next`
  float clip_seconds = 0;                // of the present clip that have been played
  float clip_speed = 1.0f;
  Vec3 earlier_step;                     // his step 3/60 s ago
  std::array<int32_t, 2> frames_since{};  // DribbleSituation::frames_since
  const KickSpoilers* spoilers = nullptr;  // none: nobody can spoil the kick
};

struct KickResult : BodyOrder {
  bool missing = false;                  // the original does something here that is not ported
  bool meets = false;                    // the movement comes to its touch of the ball in this frame
  std::optional<int32_t> leaves_for;     // the action that takes over
  std::optional<int32_t> speed_class;    // MoveSituation::speed_class for it
  std::optional<float> way;              // PlayerMovement::way
};

// What the rules read of a kick under way, out of its memory.
void kick_in_memory(Kicker& kicker, const KickMemory& memory, const PlayerMovement& motion, const KickView& view, MatchRandom& random);
// Whether he may begin now, and a movement for the command. True: it is in `memory` and the action can begin, or go on with it.
// Otherwise the command can be asked again. 0x140724CC0
bool look_for_kick(const KickOrder& order, KickMemory& memory, const PlayerMovement& motion, const KickView& view, MatchRandom& random);
// One frame. `order`: the command of this frame, repeated while its power rises; none when no kick is asked for. A command that comes too late or changes too
// much is not taken: KickResult says nothing about it, the kick goes on.
KickResult kick_frame(const KickOrder* order, KickMemory& memory, const PlayerMovement& motion, const KickAround& around, MatchRandom& random);
// Another action takes over without the kick having asked for it (kick_frame does this by itself when it leaves). Returns MoveSituation::speed_class for it.
int32_t end_kick(KickMemory& memory, const PlayerMovement& motion, const KickAround& around);
// Whether the kick lets go of him for a skill move, which can also come out of the swing: a movement that only looks like a kick lets go until 6/60 s before its touch. 0x140724820
bool may_leave_kick_for_skill(const KickMemory& memory, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate);
// Whether a stagger or a fall may interrupt it. in_the_air: PlayerAction::in_the_air. 0x140724820
bool may_stagger_in_kick(const KickMemory& memory, int32_t clip, bool in_the_air);
// Whether he may break it off for a duel: until 3/60 s before the touch, which is `until_touch` frames away. 0x140724820
bool may_duel_in_kick(const KickMemory& memory, const anim::AnimationData& animation, int32_t clip, int32_t until_touch, bool in_the_air, float rate);
// What the movement tells the shot.
ShotStyle shot_style(const KickMemory& memory, int32_t action);  // 0x140723990

}  // namespace pes::match
