// How a player with the ball moves: which step with the ball comes next, when the present one is left, and how he runs after a ball that is ahead of
// him. One call per frame, like move_player for a player without the ball. The touch of the ball itself follows from the clip (ball_contacts.h).
// Source: PES2021.exe 1.01.00, the action 0x1425E2450: 0x1407B37D0 and what it calls.
// fidelity: exact against the original functions run in the emulation oracle for the steps listed in docs/me/slice-b.md; what is not ported there says so
// in DribbleResult::missing and leaves the player as he is.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <type_traits>

#include "match/kick_solver.h"
#include "match/player_move.h"

namespace pes::match {

// What he does with the ball, numbered as in the original. Names from the clips and conditions; the ones without a name are not ported.
enum class DribbleStep : uint8_t {
  entering,        // the action begins
  waiting,         // stands with the ball
  waiting_2,
  first_step,      // out of standing
  stepping,        // a step or a turn with the ball
  changed_step,    // another step than the one he had begun
  faster_step,     // a step that speeds up or starts (series other than normal and short_touches)
  running_after,   // the ball is ahead, no touch planned
  closing_in,      // the same, to stop it
  stopping_ball,   // a step to a place he was told to face
  turning_to_point,  // on the spot, to look at a place he was told
  received,        // has the ball under control, or waits with it before an opponent
  close_step,      // with an opponent at his side
  turning_after,   // turns after a ball beside or behind him
  checking,        // breaks a step off to go to the other side or to stop
  checking_other_foot,
  slow_checking, slow_checking_other_foot,  // the same out of standing
  stopping_turn,   // turns on the spot and stops the ball
  step_19,
  after_check, after_slow_check,  // the steps that follow
  catching_up,     // a clip that runs up to a ball too far ahead for a step
  received_moving, step_24
};

// The clips a step is taken from (0 to 17 in the original). Names from use, probable.
enum class DribbleSeries : uint8_t {
  normal, start, start_fast, speeding_up, speeding_up_2, halt, halt_10, from_side_start, from_side_speeding, short_touches, halt_and_face, start_11, start_12, close,
  after_check, after_slow_check, dodge, series_17
};

// What a dribbling player keeps from frame to frame.
struct DribbleMemory {
  DribbleStep step = DribbleStep::entering, step_before = DribbleStep::entering;
  DribbleSeries series = DribbleSeries::normal;
  int8_t pace = 3;                 // 0 close, 1 running, 2 sprinting, 3 not yet known
  int8_t next_pace = 0;            // from the touch on
  int8_t looks = 0;                // 0 ahead, 1 and 2 at a point, 3 not set
  int8_t turn_class = 9;           // of the step, an index of the clip table's columns
  int8_t spin_at = -1;             // clip frame from which the body turns into the new way
  uint8_t touched = 0;             // 3 before the touch, 0 touched, 2 left without (probable)
  bool swapped = false;            // the clips of the other foot
  bool ball_high = false;
  bool begun_with_manner = false;  // while manner 1 was asked for, and the way of the turn counted
  int8_t bend_from = 0, bend_to = 0;     // clip frames
  bool avoided = false;            // bent his way around an opponent in the last frame (probable)
  float way = 0;                   // before the step
  float turn = 0;                  // of the body before its clip turns it, degrees
  float play_speed = 1.0f;
  float strength = 1.0f;           // of the touch
  float step_way = 0;              // the ball's way seen from the step
  float new_facing = 0;            // after the step
  float goal_way = 0;              // where the step goes
  float asked_way = 0;             // the last way asked for
  float bend = 0;
  float way_before_step = 0;       // his direction when the step began
  float meant_way = 0;             // the way his last step with the ball was meant for, of any action
  Vec3 look_at;
  Vec3 touch_place;                // where he stands at the next touch, as planned; of clips that turn to any side, where the ball is then
  int32_t high_frame = -1;         // match frame of the last look at a high ball
  uint16_t long_touch_rest = 0;    // frames until the next long touch is a full one; counts down in every frame of the match
  uint16_t unused = 0;             // no padding: part of the match state
};
static_assert(std::is_trivially_copyable_v<DribbleMemory> && sizeof(DribbleMemory) == 16 + 11 * sizeof(float) + 2 * sizeof(Vec3) + 2 * sizeof(int32_t));

// What the decision or the controller asks of him.
struct DribbleOrder {
  Vec3 target;
  Vec3 look_at;
  int32_t looks = 0;        // 0 ahead, 1 or 2 at look_at
  float speed = 0;          // 0 to 1; from 0.55 on he runs, from 0.71 on he sprints
  int32_t manner = 0;       // 1 and 2 change the steps (meaning not established)
  int32_t work = 0;         // number of the task; 5 shields the ball (probable)
  int32_t kind = 0;         // of this action
  int32_t next = KickRecord::kNoKickType;  // the kick planned after it
  bool long_touch = false;  // pushes the ball far ahead (probable)
  bool chases = false;      // goes for the ball at once (probable)
  float wait = -1.0f;       // meaning not established
  float highest = 0;        // TrapOrder::highest, for a ball that gets too high for a step
};

struct DribbleAbilities {   // live ones, 0 to 99 unless noted
  uint8_t dribbling = 0;    // 23
  uint8_t tight_possession = 0;  // 24 (name probable)
  uint8_t control = 0;      // 25 (name probable)
  uint8_t speed = 0;        // 39
  uint8_t acceleration = 0; // 43
  uint8_t physical = 0;     // 40 (name probable)
  uint8_t weak_foot_use = 0, weak_foot = 0;  // 53, 38; 0 to 3
  bool left_footed = false; // 52 (which value is which foot is probable)
  uint8_t style = 0;        // 16: 1 and 2 have steps of their own
  bool lifts = false;       // skill 3 (name probable)
};

// From the section "dribble.o" of the game's constant_player.bin.
struct DribbleConstants {
  float most_sprinting = 0, most_running = 0, most_close = 0;  // the widest turn at full speed out of these paces, degrees; wider ones are cut
  bool checks_steps = false;       // DribbleStep::checking and slow_checking
  bool steps_close = false, always_steps_close = false;        // DribbleStep::close_step, with an opponent so many metres away or without one
  float close_metres = 0;
};
DribbleConstants decode_dribble_constants(std::span<const uint8_t> section);

struct TableEntry;   // player_table_dribble.h
struct TrapOrder;    // trap_choice.h

struct DribbleSituation {
  const MoveSituation& around;
  const DribbleConstants& constants;
  DribbleAbilities abilities;
  float clip_seconds = 0;              // of the present clip that have been played
  float clip_speed = 1.0f;             // at which it is played now
  int32_t touch = 0;                   // number of the touch that is next in the present clip
  bool touch_counts = true;            // the ball has not met this part of his body yet
  float pace = -1.0f;                  // of the run he is in, 0 to 1; -1 while another clip plays (0x141AF32E0)
  float to_goal = 0;                   // metres to the goal he attacks
  int32_t action_frames = 0;          // since his action began, at most 255 (+10266 of the original's action object)
  std::array<int32_t, 2> frames_since{};  // since action 16 or DribbleStep 12 began, and since he last began to trap the ball (72); at most 255 (+10260, +10262)
  bool crossfades = false;             // the clip before is still being faded out (0x141AF4120)
  int32_t since_dodge = 255;           // frames since he left a dodge, at most 255 (+10261)
  uint32_t number = 0;                 // in the game's data, for the few who have clips of their own
  bool steps_on_ball = false;          // Skill::StepOnSkillControl
  const TableEntry* table = nullptr;   // the dribble by the table, which then takes over in some of his steps (leaves_for kTableDribble); without one it is switched off
  const std::function<bool(const TrapOrder&)>* begins_trap = nullptr;   // looks for a movement that takes a ball too high for a step, and begins it (leaves_for kBallTrap); without one there is none
  std::optional<Vec3> glide_extra;     // while a way of BodyOrder::Glide is under way: what it adds to each step so that he arrives (0x141EB3320, 0x141EB3330)
};

inline constexpr int32_t kBallTrap = 7;       // DribbleResult::leaves_for: DribbleSituation::begins_trap has found a movement; it is to begin in this very frame
inline constexpr int32_t kTableDribble = 93;   // DribbleResult::leaves_for: a row of the table was found and is played from the next frame on

struct DribbleResult : BodyOrder {
  bool touches = false;                // the clip meets the ball in this frame
  bool missing = false;                // the original does something here that is not ported
  std::optional<float> pace;           // to run at from now on
  std::optional<int32_t> shown_clip;   // the clip that stands for a mixed run at its present pace
  bool meets = false;                  // that touch counts: the ball is not still on its way from another touch
  std::optional<KickRecord> kick;      // what it does to the ball
  std::optional<int32_t> leaves_for;   // the action that has to take over
  std::optional<int32_t> touch;        // DribbleSituation::touch from now on
};

DribbleResult dribble(const DribbleOrder& order, DribbleMemory& memory, const PlayerMovement& motion, const DribbleSituation& situation, MatchRandom& random);

// Whether a kick may take over from this step: not between the step's own touch and the point where its clip may be left. 0x1407B9280
bool may_kick_out_of_dribble(DribbleStep step, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate);
// Whether a duel may: like a kick, but a stop with the ball has to be over. 0x1407B9280
bool may_duel_out_of_dribble(DribbleStep step, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate);
// Whether it lets something surprise him: a new step only at its beginning and when it is over. 0x1407B9280
bool may_be_surprised_in_dribble(DribbleStep step, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate);
// Whether he may dodge: like a kick, and in the steps with the ball also when the clip has gone on for a third of a second.
bool may_dodge_out_of_dribble(const DribbleMemory& d, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate);
// How fast he leaves the action, as the class with which his next one begins (MoveSituation::speed_class). `clip_frames`: match frames the clip has
// played. 0x1407B3650
int32_t speed_class_after(const DribbleMemory& memory, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float kmh, float rate);

// How fast he is in his step, 1 to 5; what an action asks that takes over from it. `touch_frame`: match frame of the clip's touch. 0x1407B3D70
int32_t dribble_class(DribbleStep step, const PlayerMovement& motion, const anim::AnimationData& animation, int32_t clip_frames, int32_t touch_frame, float kmh, float rate);

// The touch as the ball takes it: `planned` is DribbleResult::kick, to be solved like every kick (solve_kick); no error is added to it. `place` is the
// player's at the touch, `ball_way` the direction the ball comes in. 0x1407A5650
KickRecord dribbled_kick(const KickRecord& planned, DribbleSeries series, int32_t player, const Vec3& place, const BallPath& ball, float ball_way, float rate);

// A mixed run after the ball (steps running_after and closing_in) is known by the clip that its pace is nearest to.
int32_t clip_of_run(RunSet set, float pace);

}  // namespace pes::match
