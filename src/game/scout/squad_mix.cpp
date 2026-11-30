#include "scout/squad_mix.h"

#include <map>

#include "scout/club_plan.h"

namespace pes::scout {

void squad_mix(const ml::World& w, ml::Team& tm) {
  const uint32_t n = uint32_t(tm.roster.size());
  if (n == 0) return;
  std::map<uint16_t, uint32_t> regions;
  std::array<uint32_t, 3> ages{};
  for (uint32_t idx : tm.roster) {
    ++regions[uint16_t(w.players[idx].f144)];
    const int age = w.players[idx].age & 0xFF;
    ++ages[age < 24 ? 0 : age < 30 ? 1 : 2];
  }
  for (size_t i = 0; i < 3; ++i) {
    uint16_t key = 0xFFFF;
    uint32_t most = 0;
    for (const auto& [r, c] : regions) if (most <= c) { key = r; most = c; }  // ascending keys, <=: the largest id among equals
    tm.mix_region[i] = key;
    tm.mix_region_share[i] = uint8_t(most * 100 / n);
    regions.erase(key);
  }
  for (size_t i = 0; i < 3; ++i) tm.mix_age_share[i] = uint8_t(ages[i] * 100 / n);
}

void build_squad_mixes(ml::World& w) {
  for (ml::Team& tm : w.teams)
    if (agent_club(tm) && !tm.roster.empty()) squad_mix(w, tm);
}

}  // namespace pes::scout
