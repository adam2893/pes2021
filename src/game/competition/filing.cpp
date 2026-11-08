#include "competition/filing.h"

#include <algorithm>

namespace pes::competition {

const KickoffRow* KickoffTable::find(int reg) const {
  for (const KickoffRow& r : rows) {
    if (r.id == reg) return &r;
    for (const Alias& a : aliases)
      if (a.id == r.id && std::find(a.members.begin(), a.members.end(), reg) != a.members.end()) return &r;
  }
  return nullptr;
}

Slot pick_match_slot(const KickoffTable& t, int reg, int reg_type, int round, Xorshift128& rng) {
  const KickoffRow* row = t.find(reg);
  static const std::vector<int> none;
  auto list = [&](int off) -> const std::vector<int>& {
    if (!row) return none;
    const auto it = row->lists.find(off);
    return it == row->lists.end() ? none : it->second;
  };
  const std::vector<int>* l = &none;
  if (reg_type == 3) {
    switch (round) {
      case 0x2E: l = &list(0x90); break;
      case 0x2F: l = &list(0xA0); break;
      case 0x30: l = &list(0xB0); break;
      case 0x33: l = &list(0xC0); break;
      case 0x34: l = &list(0xD0); break;
      case 0x35: l = &list(0xF0); break;
      case 0x36: l = &list(0xE0); break;
    }
  } else {
    l = rng.below(100) < (row ? row->share : 0xFFFFFFFFu) ? &list(0x70) : &list(0x80);
  }
  Slot s;
  if (l->empty()) {
    s.hour = rng.below(2) == 0 ? 0xF : 0x13;
  } else {
    const int v = (*l)[rng.below(uint32_t(l->size()))];
    s.hour = v / 100;
    s.minute = v % 100;
  }
  s.night = s.hour > 0x10;
  return s;
}

bool venue_needed(const VenueReg& r, int round, int leg) {
  if (!r.found) return false;
  if (r.type == 2) return true;
  const int k = r.kind;
  if (k == 0x1B || (k >= 0x21 && k < 0x25)) return true;
  if (k == 0x67) return false;
  if (k == 100 || k == 0x65 || k == 0x66) return true;
  if (k == 0x36) return round == 0x35;
  if (r.parent != 0x3F) {
    if (k == 0x46) return round == 0x35;
    if (k != 0x47 && k != 0x48 && r.type == 3) return leg == 2;
  }
  return false;
}

namespace {
// FUN_14154e6c0: a fixed stadium for some finals, or -1. Resolved regulations 0x29 and 0x2A draw from small tables.
int fixed_venue(const VenueFixed& v, const VenueReg& r, int reg, int round, Xorshift128& rng) {
  if (r.resolved_id == 0x29 && v.pick4.size() == 4) return v.pick4[rng.below(4)];
  if (r.resolved_id == 0x2A) {
    if (round == 0x2E) return 0x46;
    if (round == 0x33 && v.pick3.size() == 3) return v.pick3[rng.below(3)];
    if (round == 0x34 || round == 0x35) return 0x53;
  }
  if (reg == 0x59) return 6;
  if (round != 0x35) return -1;
  switch (reg) {
    case 10: return 0xF;
    case 0x17: return 5;
    case 0x1A: return 0x1D;
    case 0x18: return 6;
    case 0x1B: return 0x47;
    case 0x1C: return 0x37;
    case 0x89: return 0x2A;
    case 0x8E: return 0x14;
    case 0xA4: return 0x13;
  }
  return -1;
}
}  // namespace

int pick_venue(const VenueData& v, const VenueFixed& f, const VenueReg& r, int reg, int round, uint32_t home, uint32_t away, int home_stadium,
               int away_stadium, Xorshift128& rng) {
  auto exists = [&](int id) { return std::find(v.stadiums.begin(), v.stadiums.end(), id) != v.stadiums.end(); };
  int id = fixed_venue(f, r, reg, round, rng);
  if (id < 0) {
    std::vector<int> cand;
    const bool home79 = home >> 14 == 0x79;
    for (const VenuePair& p : v.pairs) {
      if (p.kind != r.resolved_kind) continue;
      if (p.stadium == (home79 ? 1 : 0x1E)) continue;  // FUN_1414bb430 drops stadium 0x1E (1 for a 0x79 home team)
      if (p.stadium == 0 || !exists(p.stadium)) continue;
      for (int k = 0; k < p.weight; ++k) cand.push_back(p.stadium);
    }
    const bool any_pair = std::any_of(v.pairs.begin(), v.pairs.end(), [&](const VenuePair& p) { return p.kind == r.resolved_kind && p.stadium != (home79 ? 1 : 0x1E); });
    if (!any_pair && exists(0x1D)) cand.push_back(0x1D);
    const bool a79 = home >> 14 == 0x79 || (away & 0xFFFFC000u) == 0x1E4000u, a77 = home >> 14 == 0x77 || (away & 0xFFFFC000u) == 0x1DC000u;
    cand.erase(std::remove_if(cand.begin(), cand.end(), [&](int s) {
      return s == home_stadium || s == away_stadium || (a79 && s == 1) || (a77 && s == 0x1E);
    }), cand.end());
    id = cand.empty() ? 0x1D : cand[rng.below(uint32_t(cand.size()))];
  }
  if (id <= 0 || !exists(id)) id = 0x1D;
  return id;
}

}  // namespace pes::competition
