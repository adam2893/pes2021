// How a player with the ball moves: which step with the ball comes next, when the present one is left, and how he runs after a ball that is ahead of
// him. One call per frame, like move_player for a player without the ball. The touch of the ball itself follows from the clip (ball_contacts.h).
// Source: PES2021.exe 1.01.00, the action 0x1425E2450: 0x1407B37D0 and what it calls.
// fidelity: exact against the original functions run in the emulation oracle for the steps listed in docs/me/slice-b.md; what is not ported there says so
// in DribbleResult::missing and leaves the player as he is.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <type_traits>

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
  step_10, step_11, step_12,
  turning_after,   // turns after a ball beside or behind him
  step_14, step_15, step_16, step_17, step_18, step_19, step_20, step_21,
  catching_up,     // a clip that runs up to a ball too far ahead for a step
  step_23, step_24
};

// The clips a step is taken from (0 to 17 in the original). Names from use, probable.
enum class DribbleSeries : uint8_t {
  normal, start, start_fast, speeding_up, speeding_up_2, halt, halt_10, from_side_start, from_side_speeding, short_touches, halt_and_face, start_11, start_12, close,
  series_14, series_15, dodge, series_17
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
  Vec3 look_at;
  int32_t high_frame = -1;         // match frame of the last look at a high ball
};
static_assert(std::is_trivially_copyable_v<DribbleMemory> && sizeof(DribbleMemory) == 16 + 9 * sizeof(float) + sizeof(Vec3) + sizeof(int32_t));

// What the decision or the controller asks of him.
struct DribbleOrder {
  Vec3 target;
  Vec3 look_at;
  int32_t looks = 0;        // 0 ahead, 1 or 2 at look_at
  float speed = 0;          // 0 to 1; from 0.55 on he runs, from 0.71 on he sprints
  int32_t manner = 0;       // 1 and 2 change the steps (meaning not established)
  int32_t work = 0;         // number of the task; 5 shields the ball (probable)
  int32_t kind = 0, next = 0;  // of this action and the one planned after it
  bool long_touch = false;  // pushes the ball far ahead (probable)
  bool chases = false;      // goes for the ball at once (probable)
  float wait = -1.0f;       // meaning not established
};

struct DribbleAbilities {   // live ones, 0 to 99 unless noted
  uint8_t dribbling = 0;    // 23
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
};
DribbleConstants decode_dribble_constants(std::span<const uint8_t> section);

struct DribbleSituation {
  const MoveSituation& around;
  const DribbleConstants& constants;
  DribbleAbilities abilities;
  std::array<Vec3, 3> mean_steps;      // of his last frame, and the means of the last 4 and 6 at 60 per second; metres
  float clip_seconds = 0;              // of the present clip that have been played
  float clip_speed = 1.0f;             // at which it is played now
  int32_t touch = 0;                   // number of the touch that is next in the present clip
  bool touch_counts = true;            // the ball has not met this part of his body yet
  float pace = 0;                      // he runs at, 0 to 1 (0x141AF32E0)
  float to_goal = 0;                   // metres to the goal he attacks
  int32_t settled_frames = 0;          // +10266 of the original's action object, meaning not established
  std::array<int32_t, 2> body_frames{};  // +10260 and +10262 of it, frames since the body was low (probable)
  bool crossfades = false;             // the clip before is still being faded out (0x141AF4120)
  std::optional<Vec3> glide_extra;     // while a way of BodyOrder::Glide is under way: what it adds to each step so that he arrives (0x141EB3320, 0x141EB3330)
};

struct DribbleResult : BodyOrder {
  bool touches = false;                // the clip meets the ball in this frame
  bool missing = false;                // the original does something here that is not ported
  std::optional<float> pace;           // to run at from now on
  std::optional<int32_t> shown_clip;   // the clip that stands for a mixed run at its present pace
  std::optional<Vec3> ball_at;         // where the next touch is planned
  std::optional<int32_t> leaves_for;   // the action that has to take over
  std::optional<int32_t> touch;        // DribbleSituation::touch from now on
};

DribbleResult dribble(const DribbleOrder& order, DribbleMemory& memory, const PlayerMovement& motion, const DribbleSituation& situation, MatchRandom& random);

}  // namespace pes::match
