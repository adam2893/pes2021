#include "team/condition_boost.h"
#include <algorithm>
#include <utility>
#include <vector>

namespace pes::team {
namespace {
std::pair<uint32_t, float> bound_offset(int cls, int b) {
  switch (cls) {
    case 2: return {uint32_t(b), 1.0f};
    case 3:
      if (b == 1) return {2, 2.0f};
      if (b == 2) return {3, 2.0f};
      if (b == 3) return {2, 3.0f};
      return {1, 0.0f};
    case 4: return {2, 4.0f};
    default: return {1, 0.0f};
  }
}
}  // namespace

int apply_condition_boost(std::span<BoostPlayer> squad, bool derby, competition::Xorshift128& rng) {
  const size_t n = squad.size();
  std::vector<bool> cand(n, false);
  size_t ncand = 0;
  float best = 0.0f;
  for (size_t k = 0; k < n; ++k) {
    const auto& p = squad[k];
    if (!(p.devcat6 || derby)) continue;
    const auto [bound, off] = bound_offset(p.phase_class, p.bucket == 0 ? 2 : p.bucket);
    best = std::max(best, float(rng.below(bound)) + off);
    if (p.phase_class >= 2 && p.phase_class <= 4) { cand[k] = true; ++ncand; }
  }
  const float cap = std::min(16.0f, float(ncand) + best);
  const uint32_t r = rng.below(0x7FFFFFFFu);
  int total = 0;
  if (ncand) total = std::min(16, int((cap - 2.0f) * float(r) * 4.656612873077393e-10f + 2.0f));

  std::vector<size_t> leaders;
  for (size_t k = 0; k < n; ++k) if (squad[k].trait10) leaders.push_back(k);
  if (!leaders.empty()) switch (squad[leaders[rng.below(uint32_t(leaders.size()))]].level) {
      case 1: total = 2; break;
      case 2: break;
      case 3: total = int((float(total) + cap) * 0.5f); break;
      case 4: total = int(cap); break;
      default: total = 0;
    }

  std::vector<uint32_t> xi, all;
  for (size_t k = 0; k < n; ++k) {
    all.push_back(uint32_t(k));
    if (squad[k].in_xi) xi.push_back(uint32_t(k));
  }
  competition::shuffle_msvc(xi, rng);
  competition::shuffle_msvc(all, rng);

  int first = std::min(total, 5), rest = total > 5 ? total - 5 : 0;
  std::vector<bool> done(n, false);
  struct Pass { const std::vector<uint32_t>* list; bool is_first, cands_only; };
  for (const Pass& ps : {Pass{&xi, true, true}, Pass{&all, false, true}, Pass{&xi, true, false}, Pass{&all, false, false}}) {
    for (uint32_t k : *ps.list) {
      if ((ps.is_first ? first : rest) == 0) break;
      if (ps.cands_only ? !cand[k] : done[k]) continue;
      if (squad[k].level >= 4) continue;
      ++squad[k].level;
      // The second pass spends what the first left before its own count; the others spend their own.
      if (ps.is_first || (ps.cands_only && first)) --first; else --rest;
      done[k] = true;
      if (ps.cands_only) cand[k] = false;
    }
  }
  for (auto& p : squad) if (p.trait14 && p.level != 4) ++p.level;
  // Trait 6 after a poor match: the squad members rated below the player are shuffled and the first is marked (record +0x144 bit 23, not held
  // here); no level changes, but the shuffle draws.
  for (const auto& p : squad) {
    if (!p.poor_last_match) continue;
    std::vector<uint32_t> below;
    for (size_t k = 0; k < n; ++k) if (squad[k].rating < p.rating) below.push_back(uint32_t(k));
    competition::shuffle_msvc(below, rng);
  }
  return total;
}

}  // namespace pes::team
