#include "ml/entry_table.h"

#include <algorithm>
#include <set>

#include "competition/club_ranking.h"

namespace pes::ml {

std::map<int, std::vector<uint32_t>> build_entry_table(const std::vector<EntryTeam>& teams, const std::vector<EntryRow>& rows,
                                                       const std::map<int, int>& comp_key, const EntryRules& rules) {
  std::map<int, std::vector<uint32_t>> t;
  // 1. teams in name order (the loader's std::sort compares names only)
  std::vector<const EntryTeam*> order;
  for (const EntryTeam& x : teams) order.push_back(&x);
  pes::competition::msvc_sort(order, [](const EntryTeam* a, const EntryTeam* b) { return a->name < b->name; });
  for (const EntryTeam* x : order) {
    int key = x->category >= 0 && x->category < 10 ? rules.category_key[size_t(x->category)] : kNoKey;
    if (key == kNoKey) {
      if (x->national) {
        switch (x->confederation) {
          case 2: key = 0; break;
          case 3: case 7: key = 4; break;
          case 4: key = 3; break;
          case 5: key = 1; break;
          case 6: key = 2; break;
          default: break;
        }
      } else if (x->confederation == 5) {
        key = 75;
      }
    }
    if (key >= 0 && key < kNoKey) t[key].push_back(x->id);
  }
  // 2. CompetitionEntry rows by (slot - 1) | comp << 8 (16 bits), each competition claiming an empty key
  struct R { uint16_t k; uint32_t team; int comp; };
  std::vector<R> v;
  for (const EntryRow& r : rows) v.push_back({uint16_t((r.slot - 1) | r.comp << 8), r.team, r.comp});
  pes::competition::msvc_sort(v, [](const R& a, const R& b) { return a.k < b.k; });
  int current = -1, key = kNoKey;
  for (const R& r : v) {
    if (r.comp != current) {
      const auto it = comp_key.find(r.comp);
      const int k = it == comp_key.end() ? kNoKey : it->second;
      if (k < 0 || k >= kNoKey || !t[k].empty()) continue;  // the comp does not become current: its next row is checked again
      current = r.comp;
      key = k;
    }
    t[key].push_back(r.team);
  }
  // 3. aggregates: sorted unions
  for (const auto& [dst, src] : rules.aggregates) {
    std::set<uint32_t> u;
    for (int s : src)
      if (const auto it = t.find(s); it != t.end()) u.insert(it->second.begin(), it->second.end());
    t[dst].assign(u.begin(), u.end());
  }
  for (auto it = t.begin(); it != t.end();) it = it->second.empty() ? t.erase(it) : std::next(it);
  return t;
}

}  // namespace pes::ml
