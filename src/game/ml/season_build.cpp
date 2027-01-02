// Season builds, part 3: the July and January drivers, free_include_key and the World Cup qualifiers. The helpers and refile_regulation are in
// season_refile.cpp, the list rules and draws in season_lists.cpp (split 2026-11-22, no behaviour change).
#include "ml/season_build.h"
#include "ml/season_detail.h"
#include "ml/standings_world.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <tuple>
#include <set>

#include "competition/derby.h"
#include "competition/fixtures.h"
#include "competition/league_order.h"
#include "ml/continental_next.h"
#include "ml/creation_entrants.h"
#include "ml/season_creation.h"
#include "team/rating.h"

namespace pes::ml {
using namespace season_detail;

namespace {
SeasonBuildReport build_regs(World& w, const MlTables& t, std::vector<int> regs, bool calendar, int calendar_year, Xorshift128& rng,
                             const std::map<uint32_t, int>* keys, const std::map<int, std::vector<uint32_t>>& given) {
  SeasonBuildReport R;
  std::map<uint32_t, int> own;
  if (!keys) { own = season_team_keys(w, t.development); keys = &own; }
  // The event keys whose leagues have not finished a season take their lists as at creation, drawn, and are filed in store order.
  const CreationEntrants first = first_season_entrants(w, t, rng, *keys, calendar ? creation_event_keys(t.competitions, 0, calendar_year) : kCreationEventKeys);
  auto final_lists = first.lists;
  for (const auto& [id, l] : given) if (calendar) final_lists[id] = l; else final_lists.erase(id);
  auto lists = lists_for(w, t, regs, calendar, rng, keys, given, final_lists);
  regs = fill_order(w, regs, calendar);
  const auto place = [&](int r) { return std::find(first.order.begin(), first.order.end(), r) - first.order.begin(); };
  std::stable_sort(regs.begin(), regs.end(), [&](int a, int b) { return place(a) < place(b); });
  std::map<int, std::vector<int>> kids;
  // ResetRegulation on every touched regulation (and its children) first, then the fills.
  for (int r : regs) {
    for (const auto& [id, c] : w.reg_words) if (id != r && c.w76 == r) kids[r].push_back(id);
    R.records_freed += free_records(w, r).size();
    for (int k : kids[r]) R.records_freed += free_records(w, k).size();
    // Competition_TeamSlot_ClearForRegulations frees the slots with the records (call-site list: guess, checked on probe 77 7 -> 8)
    std::vector<int> cleared{r};
    cleared.insert(cleared.end(), kids[r].begin(), kids[r].end());
    clear_competition_slots(w, cleared);
  }
  for (int r : regs) {
    ++R.touched;
    const World::RegWords& rw = *reg_of(w, r);
    const auto it = lists.find(r);
    auto release = [&](int id) { w.reg_teams.erase(id); ++R.regs_freed; };
    if (it == lists.end()) {
      release(r);
      for (int k : kids[r]) release(k);
      continue;
    }
    ++R.lists_set;
    const std::vector<uint32_t>& list = it->second;
    if (stored_without_build(r)) {
      w.reg_teams[r] = list;
    } else if (rw.type == 1 || rw.type == 3) {
      const auto recs = refile_regulation(w, t.competitions, r, list, rng, true, &R.undated, calendar_year);
      R.regs_filed += !recs.empty();
      R.records_filed += recs.size();
    } else {
      w.reg_teams[r] = list;
      if (rw.type == 2 || rw.type == 5 || rw.type == 6) enter_competition(w, r, list);  // entered without fixtures (BuildFixturesAndEnter)
    }
    if (rw.type == 2) {
      for (int k : kids[r]) {
        const int slot = k >> 10;
        if (r == 2 && slot >= 1 && list.size() >= size_t(2 * slot)) {
          const std::vector<uint32_t> pair{list[size_t(2 * slot - 2)], list[size_t(2 * slot - 1)]};
          const auto recs = refile_regulation(w, t.competitions, k, pair, rng, true, &R.undated);
          ++R.regs_filed;
          R.records_filed += recs.size();
        } else release(k);
      }
    }
  }
  return R;
}
}  // namespace

SeasonBuildReport run_season_build(World& w, const MlTables& t, Xorshift128& rng, const std::map<uint32_t, int>* keys,
                                   const std::map<int, std::vector<uint32_t>>& given) {
  std::vector<int> regs;
  for (int r : t.competitions.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
  // The lists stored on the reg 83 final day (regs 3, 2, 5; reg 7's holders) are this build's input: Competition_NextList_Redraw
  // (0x1413564C0) draws reg 2 again from its stored order (probe 48: the build's input order equals dump 5's stored list) and the
  // fill makes them live; no stored list is left after the switch (probe 48 dump 6). A caller's `given` list takes precedence.
  std::map<int, std::vector<uint32_t>> in = given;
  for (int r : {7, 3, 2, 5})
    if (const auto it = w.next_entrants.find(r); it != w.next_entrants.end() && !in.count(r)) in[r] = it->second;
  const auto R = build_regs(w, t, regs, false, 0, rng, keys, in);
  w.next_entrants.clear();
  return R;
}

SeasonBuildReport run_year_build(World& w, const MlTables& t, int year, Xorshift128& rng, const std::map<uint32_t, int>* keys,
                                 const std::map<int, std::vector<uint32_t>>& given) {
  return build_regs(w, t, calendar_build_regs(w, t.competitions), true, year, rng, keys, given);
}

size_t free_include_key(World& w, const CompetitionTables& t, int key) {
  size_t n = 0;
  const auto it = t.include_regs.find(key);
  if (it == t.include_regs.end()) return 0;
  for (int r : it->second) {
    if (!reg_of(w, r)) continue;
    n += free_records(w, r).size();
    w.reg_teams.erase(r);
    clear_competition_slots(w, {r});  // ResetRegulation's slot part
  }
  return n;
}

namespace {
// Competition_TeamList_SortByNationRank (0x14152DB50): exchange sort on the national ranking, best first; a team without a record ranks last.
void sort_by_nation_rank(const World& w, std::vector<uint32_t>& l) {
  const auto rank = [&](uint32_t h) {
    for (const auto& [th, r] : w.nation_ranking) if (th == h) return r;
    return 0xFFFFFFFFu;
  };
  for (size_t i = 0; i < l.size(); ++i)
    for (size_t j = i + 1; j < l.size(); ++j)
      if (rank(l[j]) < rank(l[i])) std::swap(l[i], l[j]);
}
// The entry keys of each regulation FUN_14135E760 builds (FUN_14150C930 0x14150C930: case 0x24 pushes key 0, 0x25 key 2, 0x26 key 3, 0x27 key 4,
// 0x28 key 1; 0x29 key 0, 0x2C key 4, 0x2E key 1, 0x68 key 2 then key 3: it falls through into 0x26's case).
std::vector<int> qualifier_entry_keys(int reg) {
  switch (reg) {
    case 36: case 41: return {0};
    case 37: return {2};
    case 38: return {3};
    case 39: case 44: return {4};
    case 40: case 46: return {1};
    case 104: return {2, 3};
    default: return {};
  }
}
// The regulations Competition_Season_YearTurnStepC (0x141366070) passes to FUN_14135E760, in call order.
std::vector<int> include_key_masters(int key) {
  switch (key) {
    case 9: return {kNationalFriendlies};
    case 11: return {36, 37, 38, 39, 40};
    case 12: return {44, 46, 104};
    case 13: return {41};
    default: return {};
  }
}
}  // namespace

std::vector<uint32_t> season_detail::deal_pots(const std::vector<uint32_t>& sorted, size_t groups, Xorshift128& rng) {
  if (groups == 0 || sorted.size() % groups != 0) return sorted;
  std::vector<uint32_t> flat;
  for (size_t i = 0; i < sorted.size(); i += groups) {
    std::vector<uint32_t> pot(sorted.begin() + std::ptrdiff_t(i), sorted.begin() + std::ptrdiff_t(i + groups));
    pes::competition::shuffle_teams(pot, rng);
    flat.insert(flat.end(), pot.begin(), pot.end());
  }
  std::vector<uint32_t> dealt;
  for (size_t g = 0; g < groups; ++g)
    for (size_t r = 0; r < sorted.size() / groups; ++r) dealt.push_back(flat[r * groups + g]);
  return dealt;
}

// FUN_14135E760 -> FUN_141556200 (the entrant picker) -> FUN_1415299b0 (the pot draw), read 2026-11-17; see season_build.h.
std::vector<uint32_t> wc_qualifier_entrants(const World& w, int reg, Xorshift128& rng) {
  std::vector<uint32_t> out;
  const World::RegWords* rw = reg_of(w, reg);
  const std::vector<int> ek = qualifier_entry_keys(reg);
  if (!rw || ek.empty()) return out;
  for (int k : ek) if (!w.entry_keys.count(k)) return out;
  const size_t want = rw->places();
  // Candidates: the keys' team ids as team handles (keys in push order), teams with 11 or more squad players (team +0x424 bits 16-22; the
  // roster length stands in for it).
  std::vector<uint32_t> cand, user;
  for (int k : ek)
    for (uint32_t id : w.entry_keys.at(k))
      for (const Team& tm : w.teams)
        if (tm.handle >> 14 == id) {
          if (tm.roster.size() >= 11) { cand.push_back(tm.handle); if (tm.user) user.push_back(tm.handle); }
          break;
        }
  // User-controlled sides (+0x41D != 0xFF) go first, shuffled; then the rest by national ranking (the Master League game kind, 9 or 10); reg 0x2E
  // is not in the picker's ranking list, so its rest is shuffled (0x141556200, read session 145).
  pes::competition::shuffle_teams(user, rng);
  if (reg == 46) pes::competition::shuffle_teams(cand, rng);
  else sort_by_nation_rank(w, cand);
  for (const auto* src : {&user, &cand})
    for (uint32_t h : *src) {
      if (out.size() >= want) break;
      if (!contains(out, h)) out.push_back(h);
    }
  // The pot draw (DrawByRegulation 0x24 to 0x28 -> FUN_1415299B0): +0x307 & 0x3F groups; the list sorted by ranking (+0x230 = 1), cut into pots of
  // that many, each pot shuffled; group g takes the g-th team of every pot; the groups follow each other.
  const size_t groups = rw->groups();
  if (groups == 0 || out.size() % groups != 0) return out;
  sort_by_nation_rank(w, out);
  return season_detail::deal_pots(out, groups, rng);
}

WcBuildReport build_wc_qualifiers(World& w, const MlTables& t, int year, Xorshift128& rng, const std::map<int, std::vector<uint32_t>>& given) {
  return build_include_keys(w, t, {11}, year, rng, given);
}

int include_key_event_year(const CompetitionTables& t, int key, int date_year) {
  for (const auto& e : t.season_events)
    if (e.key == key && e.day == 216) return e.year < 0 ? -1 : e.year + (key == 13 && (date_year == 2020 || date_year == 2021) ? 1 : 0);
  return -1;
}

std::vector<uint32_t> national_friendlies(const World& w, const CompetitionTables& t, int year, Xorshift128& rng) {
  const Team* own = w.team_of(w.national_job);
  if (!own) return {};
  int tournament = 0;  // the national tournament that begins on the same day: the first due event of the table
  for (const auto& e : t.season_events)
    if (e.key != 9 && e.day == 216 && !(e.key == 13 && year == 2021) && (year - include_key_event_year(t, e.key, year)) % 4 == 0) { tournament = e.key; break; }
  size_t want = 12;
  if (tournament == 10 || tournament == 12 || tournament == 13) want = 10;
  if (tournament == 11) {  // qualifiers: the fewer free days, the larger the groups of his confederation
    if (own->kind == 0) want = 6;
    else if (own->kind == 1 || own->kind == 2 || own->kind == 4) want = 4;
    else return {};
  }
  const auto at = [&](uint32_t rank) {
    const auto it = std::find_if(w.nation_ranking.begin(), w.nation_ranking.end(), [&](const auto& e) { return e.second == rank; });
    return it == w.nation_ranking.end() ? kInv : it->first;
  };
  const auto entry = std::find_if(w.nation_ranking.begin(), w.nation_ranking.end(), [&](const auto& e) { return e.first == own->handle; });
  const uint32_t rank = entry == w.nation_ranking.end() ? 0 : entry->second, all = uint32_t(w.nation_ranking.size());
  const uint32_t from = rank > 25 ? rank - 25 : 1, to = std::min(rank == 0 ? 25 : std::max(rank, 16u), all);
  std::vector<uint32_t> pool, out{own->handle};
  const auto take = [&](uint32_t r) { if (const uint32_t h = at(r); h != kInv && h != own->handle) pool.push_back(h); };
  for (uint32_t r = from; r < to; ++r) take(r);
  for (uint32_t r = 0; r < all && pool.size() < want; ++r) take(r);  // reached with fewer than about 15 nations only
  pes::competition::shuffle_teams(pool, rng);
  for (; out.size() < want + 1 && !pool.empty(); pool.pop_back()) out.push_back(pool.back());
  return out;
}

// Competition_Regulation_SetEntrants and the round records of the fixture builder, for a regulation that is not held every season.
void season_detail::set_counts(World& w, int reg, size_t teams, size_t rounds) {
  World::RegWords& r = w.reg_words.at(reg);
  r.w300 = (r.w300 & ~(0x3Fu << 19)) | uint32_t(rounds) << 19;
  r.w304 = (r.w304 & ~0x100u) | (teams ? 0x100u : 0);
  r.w308 = (r.w308 & ~(0x7Fu << 16)) | uint32_t(teams) << 16;
  for (auto& [id, n] : w.regs) if (id == reg) n = int(teams);
}

WcBuildReport build_include_keys(World& w, const MlTables& t, const std::vector<int>& keys, int year, Xorshift128& rng,
                                 const std::map<int, std::vector<uint32_t>>& given) {
  WcBuildReport R;
  std::vector<int> regs, masters;
  for (int key : keys) {
    const auto inc = t.competitions.include_regs.find(key);
    if (inc == t.competitions.include_regs.end()) continue;
    for (int r : inc->second) if (reg_of(w, r)) regs.push_back(r);
    for (int m : include_key_masters(key)) masters.push_back(m);
  }
  // ResetRegulation on every regulation of the keys (FillEntrantLists), then the stored lists: the masters' picks and their children's equal
  // slices. Every list of the day is drawn before any fixture is filed (probe 115: regs 36 to 41 take 92 consecutive draws).
  for (int r : regs) {
    R.records_freed += free_records(w, r).size();
    w.reg_teams.erase(r);
    if (r == kNationalFriendlies) set_counts(w, r, 0, 0);
  }
  clear_competition_slots(w, regs);  // ResetRegulation's slot part, as in build_regs
  std::map<int, std::vector<uint32_t>> lists;
  for (int m : masters) {
    if (std::find(regs.begin(), regs.end(), m) == regs.end()) continue;
    const auto g = given.find(m);
    if (m == kNationalFriendlies) {
      if (auto l = national_friendlies(w, t.competitions, year, rng); !l.empty()) lists[m] = std::move(l);
      continue;
    }
    lists[m] = g != given.end() ? g->second : wc_qualifier_entrants(w, m, rng);
    if (g == given.end() && reg_of(w, m)->type == 3) {  // reg 0x2E: Competition_Season_DrawPots, as the national cups (team rating, pots of 4)
      const auto team_keys = season_team_keys(w, t.development);
      pes::competition::sort_by_key_desc(lists[m], [&](uint32_t h) { const auto k = team_keys.find(h); return uint8_t(k == team_keys.end() ? 0 : k->second); });
      if (const auto tb = t.competitions.pot_tables.find(unsigned(lists[m].size())); tb != t.competitions.pot_tables.end()) pes::competition::draw_pots(lists[m], tb->second, rng);
    }
    std::vector<int> kids;
    for (const auto& [id, c] : w.reg_words) if (id != m && c.w76 == m) kids.push_back(id);  // ascending ids, as the game's child order (probe 38: 1063, 2087)
    if (kids.empty() || lists[m].size() % kids.size() != 0) continue;
    const size_t per = lists[m].size() / kids.size();
    for (size_t k = 0; k < kids.size(); ++k)
      lists[kids[k]].assign(lists[m].begin() + std::ptrdiff_t(k * per), lists[m].begin() + std::ptrdiff_t((k + 1) * per));
  }
  // The masters in their call order, each followed by its children: parents keep their list, group children and the knockout file their fixtures in
  // the lowest free slots (probe 114: regs 44, 46, 104; the include table has 104 first).
  const auto place = [&](int r) { return std::find(masters.begin(), masters.end(), r & 0x3FF) - masters.begin(); };
  std::stable_sort(regs.begin(), regs.end(), [&](int a, int b) { return place(a) < place(b); });
  // Dates: the date case's day numbers count from 1 January of year + 1, from the event day (5 August, day 216) on from 1 January of `year`.
  for (int r : regs) {
    const auto it = lists.find(r);
    if (it == lists.end()) continue;
    ++R.lists_set;
    if (reg_of(w, r)->type == 1 || reg_of(w, r)->type == 3 || reg_of(w, r)->type == 4) {
      const auto recs = refile_regulation(w, t.competitions, r, it->second, rng, true, &R.undated, year + 1, 216);
      if (r == kNationalFriendlies) set_counts(w, r, it->second.size(), recs.size());
      R.regs_filed += !recs.empty();
      R.records_filed += recs.size();
    } else {
      w.reg_teams[r] = it->second;
      const int type = reg_of(w, r)->type;
      if (type == 2 || type == 5 || type == 6) enter_competition(w, r, it->second);  // entered without fixtures, as in build_regs
    }
  }
  return R;
}

}  // namespace pes::ml
