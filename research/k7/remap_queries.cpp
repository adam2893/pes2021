#include "remap_queries.h"

#include <algorithm>

namespace pes::research::k7 {

namespace {

const pes::ml::World::RegWords* words(const pes::ml::World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  return it == w.reg_words.end() ? nullptr : &it->second;
}

int period(const pes::ml::World::RegWords& r) { return int(r.w308 >> 23 & 0x3F); }

}  // namespace

int first_league_regulation(const pes::ml::World& w, uint32_t team) {
  for (const auto& [id, n] : w.regs) {
    const auto* r = words(w, id);
    if (id == -1 || !r) continue;
    const int p = period(*r);
    if (p >= 50 || !(0x2000000000842ull >> p & 1)) continue;
    const auto lt = w.reg_teams.find(id);
    if (lt != w.reg_teams.end() && std::find(lt->second.begin(), lt->second.end(), team) != lt->second.end()) return id;
  }
  return -1;
}

int confederation_group(const pes::ml::World& w, int reg) {
  const auto* r = words(w, reg);
  if (!r) return 6;
  if (r->w76 != -1) {
    r = words(w, r->w76);
    if (!r) return 6;
  }
  switch (r->w300 >> 25 & 0xF) {
    case 0: case 2: return 2;
    case 1: return 0;
    case 3: return 5;
    case 5: return 1;
    case 6: return 4;
    default: return 6;
  }
}

int team_confederation(const pes::ml::World& w, const std::map<int, int>& country_group, uint32_t team) {
  const pes::ml::Team* t = w.team_of(team);
  if (!t || t->handle != team || t->country == 0xFFFF) return 6;
  if (!t->non_club) {
    const int g = confederation_group(w, first_league_regulation(w, team));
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

int calendar_type(const pes::ml::World& w, const pes::ml::MlTables& t, int reg) {
  const auto* r = words(w, reg);
  const int p = r ? period(*r) : -1;
  const bool league_type = r && p < 16 && (0xF9C2u >> p & 1);
  if (!league_type && reg != 99) return 5;
  if (reg == 99) return 0;
  const auto z = t.area_zone.find(int(r->w30c >> 7 & 0x3F));
  return z == t.area_zone.end() ? 5 : z->second;
}

}  // namespace pes::research::k7
