#include "competition/continental_draw.h"

#include <algorithm>
#include <numeric>
#include <optional>

namespace pes::competition {

int32_t continental_association(int32_t league_area, int32_t own_country) {
  for (const auto& kv : kLeagueAreaCountry)
    if (kv[0] == league_area) return kv[1] == 0xFFFF ? own_country : kv[1];
  return own_country;
}

std::vector<uint32_t> deal_halves(const std::vector<uint32_t>& teams, unsigned groups, const AssociationFn& assoc,
                                  Xorshift128& rng) {
  const size_t h = teams.size() / 2;
  auto out = deal_by_association({teams.begin(), teams.begin() + long(h)}, groups, assoc, rng);
  const auto second = deal_by_association({teams.begin() + long(h), teams.end()}, groups, assoc, rng);
  out.insert(out.end(), second.begin(), second.end());
  return out;
}

void sort_by_club_rank(std::vector<uint32_t>& teams, const std::function<uint32_t(uint32_t)>& rank) {
  for (size_t i = 0; i < teams.size(); ++i)
    for (size_t j = i + 1; j < teams.size(); ++j)
      if (rank(teams[j]) < rank(teams[i])) std::swap(teams[i], teams[j]);
}

std::vector<uint32_t> place_by_association(const std::vector<uint32_t>& sorted, unsigned groups,
                                           const AssociationFn& assoc, Xorshift128& rng, unsigned levels) {
  struct E { uint32_t h; int32_t a; size_t pot; };
  std::vector<E> ents;
  for (size_t i = 0; i < sorted.size(); ++i) ents.push_back({sorted[i], assoc(sorted[i]), i / groups});
  const size_t npots = (sorted.size() + groups - 1) / groups;
  std::vector<std::vector<std::optional<E>>> g(groups, std::vector<std::optional<E>>(npots));
  auto clash = [&](size_t k, size_t pot, int32_t a) {
    unsigned n = 0;
    for (size_t p = 0; p < npots; ++p) n += p != pot && g[k][p] && g[k][p]->a == a;
    return n;
  };
  // association buckets in first-seen order
  std::vector<int32_t> keys;
  std::vector<std::vector<E>> buckets;
  for (const auto& e : ents) {
    const auto it = std::find(keys.begin(), keys.end(), e.a);
    if (it == keys.end()) { keys.push_back(e.a); buckets.push_back({e}); }
    else buckets[size_t(it - keys.begin())].push_back(e);
  }
  for (const auto& b : buckets)
    for (const auto& e : b) {
      bool placed = false;
      for (unsigned lv = 1; lv <= levels && !placed; ++lv) {
        for (size_t k = 0; k < groups && !placed; ++k)  // pass A
          if (!g[k][e.pot] && clash(k, e.pot, e.a) < lv) { g[k][e.pot] = e; placed = true; }
        for (size_t k = 0; k < groups && !placed; ++k) {  // pass B: move the occupant of k to a free group
          if (clash(k, e.pot, e.a) >= lv) continue;
          const auto occ = g[k][e.pot];
          for (size_t m = 0; m < groups; ++m)
            if (!g[m][e.pot] && occ && clash(m, e.pot, occ->a) < lv) {
              g[m][e.pot] = occ;
              g[k][e.pot] = e;
              placed = true;
              break;
            }
        }
      }
      for (size_t k = 0; k < groups && !placed; ++k)  // fallback: first free slot
        if (!g[k][e.pot]) { g[k][e.pot] = e; placed = true; }
    }
  std::vector<uint32_t> order(groups);
  std::iota(order.begin(), order.end(), 0u);
  shuffle_msvc(order, rng);
  std::vector<uint32_t> out;
  for (uint32_t k : order)
    for (size_t p = 0; p < npots; ++p) out.push_back(g[k][p] ? g[k][p]->h : 0xFFFFFFFFu);
  return out;
}

}  // namespace pes::competition
