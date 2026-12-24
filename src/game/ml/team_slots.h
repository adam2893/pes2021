#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// Player_GetTeamSlot: slot 0 the club, slot 1 the national team.
struct TeamSlots {
  static constexpr uint32_t kInvalid = pes::competition::kInvalidTeamHandle;
  explicit TeamSlots(const World& world) : w(world), national(world.players.size(), kInvalid) {
    for (const Team& t : w.teams) if (t.national) for (uint32_t idx : t.roster) national[idx] = t.handle;
  }
  uint32_t get(uint32_t idx, uint32_t slot) const { return slot == 0 ? w.players[idx].team0 : slot == 1 ? national[idx] : kInvalid; }
  // The slot the regulation's row names (+0x230: 1 = national teams), else the first valid one.
  uint32_t of_regulation(uint32_t idx, const World::RegWords& r) const {
    for (const uint32_t slot : {r.w230, 0u, 1u}) if (const uint32_t h = get(idx, slot); h != kInvalid) return h;
    return kInvalid;
  }
  const World& w;
  std::vector<uint32_t> national;
};

}  // namespace pes::ml
