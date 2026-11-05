#include "team/ml_squads.h"

#include <algorithm>
#include <unordered_map>

namespace pes::team {

MlResult build_ml_squads(const MlInput& in) {
  MlResult out;
  out.rosters = in.rosters;

  std::unordered_map<uint32_t, std::vector<uint32_t>> teams_of;  // player -> teams
  for (const auto& [t, ids] : in.rosters)
    for (uint32_t p : ids) teams_of[p].push_back(t);

  std::vector<const MlPlayer*> cand;
  for (const auto& p : in.players) {
    if (p.owner == 0 || !in.is_ml_team(p.owner)) continue;
    const auto it = teams_of.find(p.id);
    if (it == teams_of.end()) continue;
    bool own = false, club = false;
    for (uint32_t t : it->second) {
      own |= t == p.owner;
      club |= !in.is_national(t);
    }
    if (!own && club) cand.push_back(&p);
  }
  std::stable_sort(cand.begin(), cand.end(), [](const MlPlayer* a, const MlPlayer* b) {
    return a->value != b->value ? a->value > b->value : a->id < b->id;
  });
  std::unordered_map<uint32_t, size_t> count;  // owner -> loans loaded
  for (const auto* p : cand) {
    const auto r = in.rosters.find(p->owner);
    const size_t base = r == in.rosters.end() ? 0 : r->second.size();
    if (base + count[p->owner] < kMlRosterCap) {
      ++count[p->owner];
      out.loaded.insert(p->id);
    }
  }

  for (const auto& p : in.players) {  // record order
    if (!out.loaded.count(p.id) || !(p.loan_end < in.ml_date)) continue;
    out.returned.insert(p.id);
    for (auto& [t, ids] : out.rosters)
      if (t != p.owner && !in.is_national(t)) ids.erase(std::remove(ids.begin(), ids.end(), p.id), ids.end());
    out.rosters[p.owner].push_back(p.id);
  }
  return out;
}

}  // namespace pes::team
