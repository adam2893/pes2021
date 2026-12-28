// A duel while it goes on: what each of its steps does in a frame, which one follows, and when the duel is over.
// Source: PES2021.exe 1.01.00, 0x14077C740 with 0x14077FFB0 (leans), 0x14077CDB0 (ahead), 0x14077DAD0 (gets between), 0x14077F480 (leans on the owner), 0x14077E2D0 (shields),
// 0x14077EA40 (meets), 0x14077E770 with 0x140780560 and 0x140776000 (breaks away); 0x14077B1F0 and 0x1407788E0 (lets go), 0x14077B140 (may still touch the ball).
// fidelity: compared with the original's functions (duel_check.py run, away). Not ported: the arm he lays on the opponent; the push against an opponent in clip 1219 (step 10); a counter of
// the team (its data +1700) that lets the one who leans in stay with an opponent he does not touch, always 0 in the recordings.
#pragma once

#include <functional>
#include <optional>

#include "match/ball_reach.h"
#include "match/duel_start.h"
#include "match/player_move.h"

namespace pes::match {

// What a running duel needs besides DuelSituation, whose `wanted` is here the place of his order.
struct DuelNow {
  DuelBody standing;            // the nearest opponent who is not on the ground
  DuelBody touched;             // whom he touches, of either team; player 255: nobody
  int32_t touches = 0;          // of the ball in this duel, with those he looked for in vain
  int32_t since_touch = 0;      // frames since anybody touched the ball,
  int32_t touch_kind = 0;       // and how (MoveMatch::touch_kind)
  float play_speed = 1.0f;      // of his clip
  bool in_play = true;
};

struct DuelOutcome {
  bool over = false;
  std::optional<DuelMove> starts;   // a clip begins, with the step he is in from now on
  std::optional<float> facing;      // at once
  bool missed = false;              // he looked for a touch and found none: counts for DuelNow::touches
};

// His steps bent towards a place, in the clip that has just begun or goes on: returns the step he makes.
using Led = std::function<Vec3(const Vec3& place, const std::optional<DuelMove>& starts)>;

DuelOutcome run_duel(const DuelSituation& situation, const DuelNow& now, const anim::AnimationData& animation, MatchRandom& random, const Led& led);

// How he goes to the ball when he breaks away (the step begins with this clip): he meets it where the clip has it, turned as he then stands.
struct Breakaway {
  BodyOrder::Glide glide;
  BodyOrder::Spin spin;
  float way = 0;                    // in which he plays it
};
Breakaway breakaway(const anim::AnimationData& animation, int32_t clip, bool mirrored, const ReachStart& from, const BallPath& ball);
// The ball's velocity after that touch, metres per frame: slowly that way, bent by up to 10 degrees towards the place he wants to go to. `ball`: where it is in the next frame.
Vec3 breakaway_touch(float way, const Vec3& place, const Vec3& ball, const Vec3& wanted, float rate);

}  // namespace pes::match
