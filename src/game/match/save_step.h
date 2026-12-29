// What a goalkeeper does before he dives: a step, a hop or a turn, or nothing.
// Source: PES2021.exe 1.01.00, 0x140745050 (which one), 0x1425E6CE0 (their clips), 0x14075E300 (how long, how far and where he then faces) with the table
// 0x14348CB00 (save_step_table.cpp: how far a clip has carried him after each tenth).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "anim/animation_data.h"
#include "match/save_clips.h"

namespace pes::match {

// The original's numbers of the ways to save, which are its action numbers too.
enum class SaveKind : int32_t { catches = 56, runs_out = 57, dives = 58, falls = 59, parries = 60, reacts = 61 };   // names probable

struct StepSituation {
  const anim::AnimationData& animation;
  SaveKind kind = SaveKind::dives;
  bool no_steps = false;          // the match waits for a penalty, or a scene runs: he stays where he is
  // The keeper, and the ball where he meets it, on the pitch.
  Vec3 place, step, ball, head;   // step: of the last frame, metres
  float facing = 0, way = 0;      // way: as PlayerMovement
  Vec3 recent_step;               // of the last two frames
  float ahead_kmh = 0, aside_kmh = 0;  // his speed to his front and to his right
  int32_t clip = 0;               // he plays now
  float body = 1.0f;
  int32_t skill = 40;             // 40 to 99, for this kind of save
  float half_length = 52.5f;      // of the pitch
  int32_t frames = 0;             // of the match until he meets the ball
  bool close = false, other_close = false;   // +112 and +113 of the order: two cases of a ball that he has to take at once. Meaning not established
  float rate = 54.0f;
  // What the search has settled so far.
  SaveClass wanted;
  uint64_t flags = 0;
  float turn = 0, new_facing = 0;      // how far and to where he is to turn
  Vec3 from_start, from_turned;        // the ball in his axes, now and once he has turned
};

struct FirstStep {
  int32_t clip = anim::kNoClip;
  Vec3 way;                     // on the pitch, until it ends
  float facing = 0;             // then
  int32_t frames = 0, least = 0, whole = 0;   // of the match: that he takes for it, that he takes at least, that the clip has
  int32_t code = 0;             // the original's number of it, 0 to 47
  int32_t mirrored = false;
};

inline constexpr int32_t kNoStep = 48;
// Which one. `turn`: degrees; `from_step`: between the way he moves and the ball.
int32_t choose_step(const StepSituation& s, float turn, float from_step, int32_t manner);
int32_t step_clip(int32_t code);

// `available`: frames that he has for it; `manner`: how the dive that has been found begins, 0 to 5.
FirstStep first_step(const StepSituation& s, int32_t available, int32_t manner);

struct StepWay { int32_t clip; std::array<float, 10> x, z; };  // metres after each tenth of the clip
std::span<const StepWay> step_ways();

}  // namespace pes::match
