#include "match/match_state.h"

#include <array>
#include <bit>

namespace pes::match {

uint64_t checksum(const MatchState& state) {
  uint64_t h = 0xcbf29ce484222325;
  for (const uint8_t byte : std::bit_cast<std::array<uint8_t, sizeof(MatchState)>>(state)) h = (h ^ byte) * 0x100000001b3;
  return h;
}

}  // namespace pes::match
