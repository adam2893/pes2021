// A foot or a hand that is led to a place on the pitch: how much of that shows while it comes and goes.
// Source: PES2021.exe 1.01.00, 0x141B25030 (comes), 0x141B25090 (goes), 0x141B20860 (from frame to frame), 0x1406FA930 (hands).
// fidelity: behavioural; docs/me/slice-c.md, "Feet that are led".
#pragma once

#include <array>
#include <cstdint>

#include "match/pitch_math.h"

namespace pes::match {

struct LimbLead {
  enum class State : int32_t { off, coming, on, going };
  State state = State::off;
  float age = 0, length = 0;  // frames, while it comes or goes
  float weight = 1.0f;        // how much of the lead shows, beside that
  Vec3 target;                // on the pitch

  bool leads() const { return state == State::coming || state == State::on; }
  void begin(float seconds, float rate);
  void end(float seconds, float rate);
  float next_share();         // once in a frame: how much of the lead shows in it
};

// What a movement wants of his hands in a frame, left and right.
struct HandsOrder {
  std::array<bool, 2> leads{};   // otherwise they go back to where the clips have them
  float fade = 0.1f;          // seconds, to come or to go
  std::array<Vec3, 2> targets;
  std::array<float, 2> weights{};
};

}  // namespace pes::match
