#include "remap_queries.h"

#include "ml/regulation_queries.h"

namespace pes::research::k7 {

int team_confederation(const pes::ml::World& w, const std::map<int, int>& country_group, uint32_t team) {
  const pes::ml::Team* t = w.team_of(team);
  if (!t || t->handle != team || t->country == 0xFFFF) return 6;
  if (!t->non_club) {
    const int g = pes::ml::confederation_group(w, pes::ml::first_league_regulation(w, team));
    if (g != 6) return g;
    static constexpr int kByCountry[][2] = {{1, 2}, {2, 0}, {3, 4}, {4, 5}, {5, 1}, {6, 2}};  // 0x142980220
    auto c = country_group.find(t->country);
    if (c == country_group.end()) c = country_group.begin();
    for (const auto& [k, v] : kByCountry) if (c != country_group.end() && c->second == k) return v;
    return 6;
  }
  if (t->national) {
    static constexpr int kByKind[][2] = {{0, 0}, {1, 4}, {2, 5}, {3, 1}, {4, 2}};  // 0x142980250
    for (const auto& [k, v] : kByKind) if (t->kind == k) return v;
  }
  return 6;
}

}  // namespace pes::research::k7
