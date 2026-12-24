// The state of a running match: plain values without pointers, so a copy is a snapshot, an assignment puts it back, and one number per frame
// tells two runs apart. Every module of the match adds its part here (ball and kicks now; players, motion, goalkeepers, team AI and referee
// later). Tuning values, player data and other things that never change during a match are no state: they are passed in separately.
//
// A part has no padding (the static_asserts below each part's definition list the size of its fields), so its bytes are its value.
#pragma once
#include <cstdint>
#include <type_traits>

#include "match/ball_path.h"

namespace pes::match {

// Data that one module writes and all others read. The game keeps two copies: readers see what was written up to the end of the last frame.
template <typename T>
struct Shared {
  T next;       // the writer's copy
  T published;  // what every other module reads
  void publish() { published = next; }
};

struct MatchState {
  uint32_t frame = 0;
  Ball ball;
  Shared<BallPath> ball_path;
};
static_assert(std::is_trivially_copyable_v<MatchState>);
static_assert(sizeof(MatchState) == sizeof(uint32_t) + sizeof(Ball) + 2 * sizeof(BallPath));

// 64-bit FNV-1a over the bytes of the state. Equal states give equal numbers; -0 and 0 count as different, as they are to the original.
uint64_t checksum(const MatchState& state);

}  // namespace pes::match
