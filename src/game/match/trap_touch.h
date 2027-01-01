// The touch of a player who takes a ball: where he means to send it, the speed and the spin that bring it there, and his mistake. For the movements of
// player_trap.h.
// Source: PES2021.exe 1.01.00, 0x14079BD10 with 0x14085E3C0 (the solver), 0x1408626D0 (the place), 0x14084B4A0 (height and spin), 0x1408614C0 (the mistake).
// fidelity: see docs/me/slice-b.md, B7.
#pragma once

#include <optional>

#include "match/kick_solver.h"
#include "match/player_trap.h"

namespace pes::match {

// What the animation says of him at the touch.
struct TouchBody {
  Vec3 normal{0.0f, 0.0f, 1.0f};    // from the part of the body that meets the ball towards the ball
  Vec3 velocity;                    // of that part, metres per frame
  std::optional<Vec3> glide_step;   // the step with which a way ends that he is drawn along (BodyOrder::Glide::last), while it goes on;
  int32_t slide = 0, settling = 0;  // PlayerBody::Glide
  float most_change = 0;
  std::optional<float> turned;      // the direction to which a turn under way has come
};

struct TouchAround {
  const TrapAround& trap;
  const TouchBody& body;
  const BallConstants& ball;
  const BallWorld& world;
  uint8_t weak_foot_accuracy = 0;   // ability 38, 0 to 3
  bool never_errs = false;          // one player of the original, number 2344, with a ball that somebody else has played
};

struct TrapTouch {
  KickRecord kick;
  Vec3 mistake;                     // TrapMemory::mistake
  float mistake_size = 0;           // negative when it makes the ball slower; the original keeps it with the touch
  float lost = 0;                   // the share of his speed it costs him
};
// Nothing for what is not ported: other kinds of traps, and the clips 3650 and 3964, which have lists of touches of their own.
std::optional<TrapTouch> touch_trapped_ball(const TrapMemory& memory, const PlayerMovement& motion, const TouchAround& around, MatchRandom& random);

}  // namespace pes::match
