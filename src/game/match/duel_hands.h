// The hands that a player who leans on an opponent lays on him: each goes to the nearest of a few places on the other one's trunk that it can reach, slowly, and is let go when that is over.
// Source: PES2021.exe 1.01.00, 0x1406FBE30 (once in a frame, after his action). In the steps that lean, 0x14077FFB0 and 0x14077F480 begin it anew in every frame.
// fidelity: compared with the original's function (duel_check.py hands).
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "match/pitch_math.h"

namespace pes::match {

struct HoldingTrunk {
  Vec3 belly, head;
  float facing = 0;   // of the trunk
};

struct HoldSituation {
  HoldingTrunk own, other;
  struct Hand {
    bool holds = false;   // it is on him, or on the way
    Vec3 collar;          // where the arm begins
    Vec3 now;             // the hand
    Vec3 led;             // to where it was led last; when he leans, the hand itself
  };
  std::array<Hand, 2> hands;   // left, right
  Vec3 step;                   // his last one
  float rate = 54.0f;
};

// Where each hand is led in this frame; none: it does not hold him any longer.
std::array<std::optional<Vec3>, 2> hold_opponent(const HoldSituation& s);

inline constexpr float kHandComesAndGoes = 0.3f;   // seconds

}  // namespace pes::match
