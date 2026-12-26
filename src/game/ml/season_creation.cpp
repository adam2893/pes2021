#include "ml/season_creation.h"

#include <algorithm>
#include <set>

#include "ml/creation_entrants.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"

namespace pes::ml {

std::vector<int> creation_build_regs(const World& w, const CompetitionTables& t, const std::vector<int>& keys) {
  std::vector<int> regs;
  for (const auto& [r, key] : t.include_table)
    if (std::find(keys.begin(), keys.end(), key) != keys.end() && w.reg_words.count(r) && std::find(regs.begin(), regs.end(), r) == regs.end())
      regs.push_back(r);
  return regs;
}

std::vector<int> creation_event_keys(const CompetitionTables& t, int day, int year) {
  std::vector<int> keys;
  for (const auto& e : t.season_events)
    if (e.day == day && (e.year < 0 || e.year == year)) keys.push_back(e.key);
  return keys;
}

CreationBuildReport run_creation_build(World& w, const MlTables& t, pes::competition::Xorshift128& rng, int year, const std::vector<int>& keys) {
  CreationBuildReport R;
  const CreationEntrants ce = creation_entrants(w, t, rng, year, nullptr, keys);
  R.issues = ce.issues;
  // The step's entries are its +0x18 vector in first-store order: StoreEntrants (0x14135B8E0) appends an entry the first time it stores a
  // regulation and overwrites the list after that; RunMLSteps (0x141367290) copies the vector to BuildSeason's id list, and
  // FillEntrantLists, BuildFixturesAndEnter and ScheduleMatches walk it in that order (read 2026-11-22).
  R.entries = ce.order;
  // FillEntrantLists: every entry is reset, then set from its stored list. The leagues FilterLeaguesByConfederation cleared go through the
  // same reset and clear without entering the step.
  std::vector<int> touched = ce.cleared;
  touched.insert(touched.end(), R.entries.begin(), R.entries.end());
  for (int r : touched) {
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
  // BuildFixturesAndEnter (0x1413AC170) calls OnCompetitionEntered for types 2, 5 and 6 without fixtures and for types 1 and 3 when their
  // builder succeeds; kind 4 is not reached at creation. The builders succeed whenever the regulation exists (read 2026-11-22:
  // BuildLeague 0x1413F36C0 returns RoundTable 0x1413F3E00, false only for a missing regulation; BuildKnockout 0x1413F49F0 likewise), also
  // with fewer than two teams. shortcut: the failure cases of the special league-group builders (0x1413F3A60, 0x1413F3010) and of the
  // knockout override path (Competition_Knockout_ApplyOverrides) are not read; neither is reached on probes 58-60.
  for (int r : R.entries) {
    const auto it = w.reg_words.find(r);
    if (it == w.reg_words.end() || !(it->second.w304 >> 8 & 1)) continue;
    const int type = it->second.type;
    if (type == 2 || type == 5 || type == 6) { R.entered.push_back(r); continue; }
    if (type != 1 && type != 3) continue;
    R.entered.push_back(r);
    const auto lt = w.reg_teams.find(r);
    if (lt == w.reg_teams.end()) continue;
    // a 1 January creation builds the calendar-year regulations: their fixture days count from 1 January of the year (as the 1 January
    // build, run_year_build); the 1 July creation's from the season (season_date)
    const auto recs = refile_regulation(w, t.competitions, r, lt->second, rng, true, &R.undated, w.day == 0 ? year : 0);
    std::set<int> rounds;
    for (const Match& m : w.matches) if (m.reg == r) rounds.insert(m.round);
    it->second.w300 = (it->second.w300 & ~(0x3Fu << 19)) | uint32_t(rounds.size() & 0x3F) << 19;
    R.regs_filed += !recs.empty();
    R.records_filed += recs.size();
  }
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
    if (is_league_type(period_of(rw)) && lk < w.league_keys.size()) {
      const auto l = w.reg_teams.find(id);
      w.league_keys[lk++].teams = l == w.reg_teams.end() ? std::vector<uint32_t>{} : l->second;
    }
  }
  return R;
}

}  // namespace pes::ml
