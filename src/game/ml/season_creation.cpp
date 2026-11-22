#include "ml/season_creation.h"

#include <algorithm>
#include <set>

#include "ml/creation_entrants.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"

namespace pes::ml {

std::vector<int> creation_build_regs(const World& w, const MlTables& t, const std::vector<int>& keys) {
  std::vector<int> regs;
  for (const auto& [r, key] : t.include_table)
    if (std::find(keys.begin(), keys.end(), key) != keys.end() && w.reg_words.count(r) && std::find(regs.begin(), regs.end(), r) == regs.end())
      regs.push_back(r);
  return regs;
}

CreationBuildReport run_creation_build(World& w, const MlTables& t, pes::competition::Xorshift128& rng, int year, const std::vector<int>& keys) {
  CreationBuildReport R;
  const CreationEntrants ce = creation_entrants(w, t, rng, year);
  // The step's entries: the stored regulations in store order, then the include vector's regulations nothing stored (probes 58 and 59: this
  // order gives the game's record indices; the include order does not).
  R.entries = ce.order;
  for (int r : creation_build_regs(w, t, keys)) if (std::find(R.entries.begin(), R.entries.end(), r) == R.entries.end()) R.entries.push_back(r);
  // FillEntrantLists: every entry is reset, then set from its stored list (an entry nothing stored gets an empty list in mode 0).
  for (int r : R.entries) {
    auto it = w.reg_words.find(r);
    if (it == w.reg_words.end()) continue;
    World::RegWords& rw = it->second;
    rw.w300 &= ~(0x3Fu << 19);  // ResetRegulation: round count 0
    const auto l = ce.lists.find(r);
    std::vector<uint32_t> live;
    if (l != ce.lists.end())
      for (uint32_t h : l->second) if (h != season_detail::kInv && live.size() < 48) live.push_back(h);
    const bool mode = l != ce.lists.end() && ce.mode.at(r);
    rw.w308 = (rw.w308 & ~(0x7Fu << 16)) | uint32_t(live.size()) << 16;
    rw.w304 = (rw.w304 & ~0x100u) | (mode ? 0x100u : 0);
    if (live.empty()) w.reg_teams.erase(r); else { w.reg_teams[r] = live; ++R.lists_set; }
  }
  // BuildFixturesAndEnter for each entry, then ScheduleMatches (refile_regulation does both per regulation; the draws come out in the same
  // order: probes 58 and 59 end at the logged generator state).
  for (int r : R.entries) {
    const auto it = w.reg_words.find(r);
    if (it == w.reg_words.end() || !(it->second.w304 >> 8 & 1) || (it->second.type != 1 && it->second.type != 3)) continue;
    const auto lt = w.reg_teams.find(r);
    if (lt == w.reg_teams.end()) continue;
    const auto recs = refile_regulation(w, t, r, lt->second, rng, true, &R.undated);
    std::set<int> rounds;
    for (const Match& m : w.matches) if (m.reg == r) rounds.insert(m.round);
    it->second.w300 = (it->second.w300 & ~(0x3Fu << 19)) | uint32_t(rounds.size() & 0x3F) << 19;
    R.regs_filed += !recs.empty();
    R.records_filed += recs.size();
  }
  // A new record's kick-off words are zero where no filing draw wrote them (the record memory is fresh at creation).
  for (Match& m : w.matches) if (m.venue < 0) m.venue = 0;
  // 0x144AF18E0 (key 0): reg 1 takes reg 7's first club.
  if (std::find(keys.begin(), keys.end(), 0) != keys.end() && w.reg_words.count(1) && w.reg_teams.count(7) && !w.reg_teams.at(7).empty()) {
    auto& l = w.reg_teams[1];
    if (l.size() < 48) {
      l.push_back(w.reg_teams.at(7).front());
      World::RegWords& rw = w.reg_words.at(1);
      rw.w308 = (rw.w308 & ~(0x7Fu << 16)) | uint32_t(l.size()) << 16;
    }
  }
  // Derived fields: +0x30A per regulation, reg 2's count, the league-type lists.
  size_t lk = 0;
  for (auto& [id, n] : w.regs) {
    const World::RegWords& rw = w.reg_words.at(id);
    n = int(rw.w308 >> 16 & 0xFF);
    if (id == 2) w.reg2_teams = n;
    const uint32_t period = rw.w308 >> 23 & 0x3F;
    if (period < 16 && (0xF9C2u >> period & 1) && lk < w.league_keys.size()) {
      const auto l = w.reg_teams.find(id);
      w.league_keys[lk++].teams = l == w.reg_teams.end() ? std::vector<uint32_t>{} : l->second;
    }
  }
  return R;
}

}  // namespace pes::ml
