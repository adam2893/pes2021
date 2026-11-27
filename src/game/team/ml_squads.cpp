#include "team/ml_squads.h"

#include <algorithm>
#include <unordered_map>

namespace pes::team {

MlResult load_ml_loans(const MlInput& in) {
  MlResult out;
  out.rosters = in.rosters;

  std::unordered_map<uint32_t, std::vector<uint32_t>> teams_of;  // player -> teams
  for (const auto& [t, ids] : in.rosters)
    for (uint32_t p : ids) teams_of[p].push_back(t);

  // Loader (exe FUN_14126A8F0): a loan is candidate when the owner and the player's club (first non-national ML team)
  // are both ML teams and differ. Per owner: squad + loaned-out > 40 cancels the lowest-rated loans; per club:
  // fewer than 11 own players (squad - loaned-in) cancels its lowest-rated loaned-in players. Both from the initial
  // lists; sorts are ascending and stable, so ties keep player record order.
  std::unordered_map<uint32_t, std::vector<const MlPlayer*>> out_of, in_at;  // owner -> loans, club -> loans
  for (const auto& p : in.players) {
    if (p.owner == 0 || !in.is_ml_team(p.owner) || p.owner == in.drop_owner) continue;
    const auto it = teams_of.find(p.id);
    if (it == teams_of.end()) continue;
    uint32_t club = 0;
    for (uint32_t t : it->second)
      if (in.is_ml_team(t) && !in.is_national(t)) { club = t; break; }
    if (club == 0 || club == p.owner) continue;
    out_of[p.owner].push_back(&p);
    in_at[club].push_back(&p);
    out.loaded.insert(p.id);
  }
  auto squad = [&](uint32_t t) {
    const auto r = in.rosters.find(t);
    return r == in.rosters.end() ? size_t(0) : r->second.size();
  };
  auto cancel_lowest = [&](std::vector<const MlPlayer*> v, size_t k) {
    std::stable_sort(v.begin(), v.end(), [](const MlPlayer* a, const MlPlayer* b) { return a->value < b->value; });
    for (size_t i = 0; i < k && i < v.size(); ++i) out.loaded.erase(v[i]->id);
  };
  for (const auto& [owner, v] : out_of)
    if (squad(owner) + v.size() > kMlRosterCap) cancel_lowest(v, squad(owner) + v.size() - kMlRosterCap);
  for (const auto& [club, v] : in_at) {
    const size_t s = squad(club);
    const size_t own = s > v.size() ? s - v.size() : 0;
    if (own < kMlOwnMin) cancel_lowest(v, kMlOwnMin - own);
  }
  return out;
}

MlResult build_ml_squads(const MlInput& in) {
  MlResult out = load_ml_loans(in);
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
