#include "ml/creation_entrants.h"

#include <algorithm>
#include <set>

#include "competition/derby.h"
#include "ml/creation_continental.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"

namespace pes::ml {
using namespace season_detail;
namespace pc = pes::competition;

namespace {

bool is_league(const World::RegWords& r) { const int p = period_of(r); return p == 1 || p == 6 || p == 11; }
bool is_cup_row(const World::RegWords& r) { return is_cup_period(period_of(r)); }  // 0x1414CCC00

struct Ctx {
  const World& w;
  const MlTables& t;
  std::map<uint32_t, uint32_t> handle_of_id;
  std::map<uint32_t, size_t> rank;  // club-ranking position, 1 = best
  CreationEntrants out;

  Ctx(const World& world, const MlTables& tab) : w(world), t(tab) {
    for (const Team& tm : w.teams) handle_of_id[tm.handle >> 14] = tm.handle;
    for (size_t i = 0; i < w.club_ranking.size(); ++i) rank.emplace(w.club_ranking[i], i + 1);
  }
  size_t rank_of(uint32_t h) const { const auto it = rank.find(h); return it == rank.end() ? SIZE_MAX : it->second; }
  // Competition_Entries_CollectHandles: an entry key's team ids as live handles, key order.
  std::vector<uint32_t> key_handles(int key) const {
    std::vector<uint32_t> v;
    if (const auto it = w.entry_keys.find(key); it != w.entry_keys.end())
      for (uint32_t id : it->second) if (const auto h = handle_of_id.find(id); h != handle_of_id.end()) v.push_back(h->second);
    return v;
  }
  bool in_key(int key, uint32_t h) const {
    const auto it = w.entry_keys.find(key);
    return it != w.entry_keys.end() && std::find(it->second.begin(), it->second.end(), h >> 14) != it->second.end();
  }
  int entry_key(int reg) const { const auto* row = t.competitions.kickoff.find(reg); return row ? row->key : 0x7B; }  // Competition_Regulation_EntryKey
  static int zone_of(const std::map<int, int>& m, int k) { const auto it = m.find(k); return it == m.end() ? 5 : it->second; }
  // The regulation table's ids in table order that pass `f`, belong to confederation `conf` and lie in the zone of event key `key`
  // (FilterLeaguesByConfederation: FUN_141576140(CountryIndex) == FUN_14157F6F0(key); regulation 99 counts as zone 0); key < 0: any zone.
  template <class F> std::vector<int> regs(int conf, int key, F f) const {
    std::vector<int> v;
    for (const auto& [id, n] : w.regs)
      if (const auto* r = reg_of(w, id); r && conf_of(*r) == conf && f(*r) &&
          (key < 0 || regulation_zone(w, t.competitions, id) == zone_of(t.competitions.key_zone, key)))
        v.push_back(id);
    return v;
  }
  const std::vector<uint32_t>& stored(int reg) const { static const std::vector<uint32_t> none; const auto it = out.lists.find(reg); return it == out.lists.end() ? none : it->second; }
  // Competition_Season_StoreEntrants (0x14135B8E0): the entry, then, when the mode is set, for a regulation of type 2 (ties) each child (+0x76 parent, table
  // order: Competition_Regulation_GetChildIds) an equal slice of the list in order (FUN_141545F00), for type 5 (an aggregate) each child
  // the whole list (read 2026-11-28; probes 62e to 62l: regs 51 and 119 into 166/167 and 168/169, regs 8 and 15 into their ties).
  void store(int reg, std::vector<uint32_t> l, bool mode = true) {
    if (!out.lists.count(reg)) out.order.push_back(reg);
    out.lists[reg] = l;
    out.mode[reg] = mode;
    const auto* r = reg_of(w, reg);
    if (!mode || !r || (r->type != 2 && r->type != 5)) return;  // the split only for a store with the mode set (disassembly 0x14135BDE9)
    std::vector<int> kids;
    for (const auto& [id, n] : w.regs) if (const auto* k = reg_of(w, id); k && k->w76 == reg) kids.push_back(id);
    if (kids.empty()) return;
    const size_t per = r->type == 2 ? l.size() / kids.size() : l.size();
    for (size_t i = 0; i < kids.size(); ++i) {
      if (r->type == 5) { store(kids[i], l, mode); continue; }
      const size_t lo = i * per;
      store(kids[i], std::vector<uint32_t>(l.begin() + long(std::min(lo, l.size())), l.begin() + long(std::min(lo + per, l.size()))), mode);
    }
  }
};

// TieredByRank (0x141352830): the candidates in three tiers (members of entry key `first`, of `second`, the rest), each by club rank.
std::vector<uint32_t> tiered(const Ctx& c, std::vector<uint32_t> cands, int first, int second) {
  // Competition_NextList_Helper54510 (0x141354510, read): a user club (+0x41D != 0xFF) is skipped while EditData +0x17893F4 is clear
  if (!c.w.club_team_lineup)
    cands.erase(std::remove_if(cands.begin(), cands.end(), [&](uint32_t h) { const Team* tm = c.w.team_of(h); return tm && tm->user; }),
                cands.end());
  std::stable_sort(cands.begin(), cands.end(), [&](uint32_t a, uint32_t b) { return c.rank_of(a) < c.rank_of(b); });
  auto tier = [&](uint32_t h) { return c.in_key(first, h) ? 0 : c.in_key(second, h) ? 1 : 2; };
  std::stable_sort(cands.begin(), cands.end(), [&](uint32_t a, uint32_t b) { return tier(a) < tier(b); });
  return cands;
}

constexpr int kQualTarget[3] = {3, 2, 5};      // Competition_QualType_ToRegulation for qual types 0, 1, 2

}  // namespace

namespace creation_detail {

std::vector<uint32_t> uefa_list(const World& w, const MlTables& t, int type, const std::map<int, std::vector<uint32_t>>& step) {
  const Ctx c(w, t);
  const auto listed = [&](int reg) { const auto it = step.find(reg); return it == step.end() ? std::vector<uint32_t>{} : it->second; };
  const std::vector<uint32_t> holders = listed(7);
  const int first = type == 2 ? 24 : 23, second = type == 2 ? 23 : 24;  // TieredByRank: keys 0x17 / 0x18, swapped for the EL
  const int target = kQualTarget[type];
  auto taken = [&](const std::vector<uint32_t>& l, uint32_t h) { return contains(l, h) || contains(listed(3), h) || contains(listed(2), h); };
  std::vector<uint32_t> out;
  // Slot rows of the country (Competition_SlotPick_RowsForCountry 0x1413B7760): rows of the qual type whose regulation is in the country.
  auto rows = [&](int league, int target_reg) {
    int n = 0;
    const auto* lr = reg_of(w, league);
    for (const auto& q : t.competitions.qual_slots)
      if (const auto* sr = reg_of(w, q.reg); sr && q.target == target_reg && area_of(*sr) == area_of(*lr)) ++n;
    return n;
  };
  const bool have_holders = holders.size() >= 2;
  // Competition_NextList_SlotPicks (0x1413561F0), confederation 1: leagues with +0x304 top bits 01, periods 1, 6, 11, table order. None is
  // complete at creation, so every league takes Helper57470.
  for (int league : c.regs(1, -1, [](const World::RegWords& r) { return (r.w304 & 0xC0000000u) == 0x40000000u && is_league(r); })) {
    const auto lt = w.reg_teams.find(league);
    if (lt == w.reg_teams.end()) continue;
    const std::vector<uint32_t>& ent = lt->second;
    int n = rows(league, target);
    // Helper57470: a holder in this league raises the count when the country's key-23 clubs (counted per holder: the holder itself or a
    // club of its association) outnumber its CL rows.
    if (type < 2 && have_holders) {
      const int cap = rows(league, 2) + rows(league, 3);
      bool cl_over = false;
      for (int i = 0; i < 2; ++i) {
        const uint32_t hd = holders[size_t(i)];
        const bool here = contains(ent, hd);
        const Team* ht = w.team_of(hd);
        int cnt = 0;
        for (uint32_t e : ent)
          if (c.in_key(23, e)) {
            const Team* et = w.team_of(e);
            if (e == hd || (et && ht && et->country == ht->country)) ++cnt;
          }
        if (cnt <= cap) continue;
        if (i == 0) { cl_over = true; if (here && type == 0) ++n; }
        else if (here) { if (!cl_over) { if (type == 0) ++n; } else if (type == 1) ++n; }
      }
    }
    int took = 0;
    for (uint32_t h : tiered(c, ent, first, second)) {
      if (took >= n) break;
      if (taken(out, h)) continue;
      out.push_back(h);
      ++took;
    }
  }
  // Helper571C0, end of the slot picks: reg 3 adds the CL holder if absent, else the EL holder if absent; reg 2 adds the EL holder if no list
  // holds it.
  if (have_holders) {
    if (type == 0) {
      if (!contains(out, holders[0])) out.push_back(holders[0]);
      else if (!contains(out, holders[1])) out.push_back(holders[1]);
    } else if (type == 1 && !taken(out, holders[1])) {
      out.push_back(holders[1]);
    }
  }
  complete_continental_list(w, t, type, true, step, out);
  return out;
}

}  // namespace creation_detail

namespace creation_detail {

// StoreEntrants of a continental list: the entry, then its children in id order (the split creation_continental already made).
void store_continental(const ContinentalList& cl, CreationEntrants& out) {
  auto put = [&](int reg, const std::vector<uint32_t>& l) {
    if (!out.lists.count(reg)) out.order.push_back(reg);
    out.lists[reg] = l;
    out.mode[reg] = cl.mode;
  };
  put(cl.reg, cl.list);
  for (const auto& [id, l] : cl.children) put(id, l);
}

// FUN_141543510: the first league regulation (periods 1, 6, 11) in table order whose live list holds the team; -1 none.
int league_of(const World& w, uint32_t team) {
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league(*r)) continue;
    const auto lt = w.reg_teams.find(id);
    if (lt != w.reg_teams.end() && contains(lt->second, team)) return id;
  }
  return -1;
}

// FUN_1415774C0 -> the relocated body 0x144B20F40 (read 2026-11-28): the team's league regulation has a country index other than 0 and
// 0x1D whose zone (Competition_Country_Zone, CompetitionTables::area_zone; regulation 99 counts as zone 0) is 1 or 2. shortcut: the body returns
// false for every team when EditData +0x1787B58 == 0x56 (no World field; 0xFFFFFFFF in probes 58-60).
bool reg106_eligible(const World& w, const CompetitionTables& t, uint32_t team) {
  const int id = league_of(w, team);
  if (id < 0) return false;
  const int a = area_of(*reg_of(w, id));
  if (a == 0 || a == 0x1D) return false;
  const auto z = t.area_zone.find(a);
  const int zone = id == 99 ? 0 : z == t.area_zone.end() ? 5 : z->second;
  return zone == 1 || zone == 2;
}

}  // namespace creation_detail

bool fill_short_list(const World& w, const CompetitionTables& t, std::vector<uint32_t>& out, size_t n, int mode) {
  std::vector<uint32_t> cand;
  for (const auto& [id, rows] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r))) continue;
    const int a = area_of(*r);
    if (a == 0 || a == 0x1D) continue;
    const int z = regulation_zone(w, t, id);
    if (mode == 1 ? (z != 0 && z != 3) : (z != 1 && z != 2)) continue;
    if (const auto it = w.reg_teams.find(id); it != w.reg_teams.end()) cand.insert(cand.end(), it->second.begin(), it->second.end());
  }
  std::map<uint32_t, uint32_t> pos;
  for (size_t i = 0; i < w.club_ranking.size(); ++i) pos.emplace(w.club_ranking[i], uint32_t(i + 1));
  return pc::fill_short_list(out, n, cand, [&](uint32_t h) { const auto it = pos.find(h); return it == pos.end() ? 0xFFFFFFFFu : it->second; });
}

namespace creation_detail {

// Competition_Reg106_BuildNextList (0x1413598C0) while the regulation has no runtime object (never held): Competition_Reg106_BuildCreationList
// (0x14135A480) takes the entry key (Competition_Regulation_EntryKey, 7 when 0x7B or more) as handles; the user club first when it is eligible and in the
// key (its entry replaced by the last one); Random_ShuffleTeams; then each entry in order, as the first team record with its id, when eligible and not
// listed yet, up to the regulation's +0x30C & 0x7F. Short of that, FUN_1413624C0 fills (mode 0, ml::fill_short_list); still short, no list.
std::vector<uint32_t> reg106_first_list(const World& w, const MlTables& t, const Team* user, pc::Xorshift128& rng) {
  const auto* r106 = reg_of(w, 106);
  if (!r106) return {};
  const Ctx c(w, t);
  int key = c.entry_key(106);
  if (key >= 0x7B) key = 7;
  std::vector<uint32_t> pool = c.key_handles(key), l;
  const size_t n = size_t(r106->w30c & 0x7F);
  if (user && reg106_eligible(w, t.competitions, user->handle))
    for (size_t i = 0; i < pool.size(); ++i)
      if ((pool[i] >> 14) == (user->handle >> 14)) {
        l.push_back(user->handle);
        pool[i] = pool.back();
        pool.pop_back();
        break;
      }
  pc::shuffle_teams(pool, rng);
  for (uint32_t p : pool) {
    if (l.size() >= n) break;
    for (const Team& tm : w.teams)
      if ((tm.handle >> 14) == (p >> 14) && reg106_eligible(w, t.competitions, tm.handle)) {
        if (!contains(l, tm.handle)) l.push_back(tm.handle);
        break;
      }
  }
  if (l.size() < n && !fill_short_list(w, t.competitions, l, n, 0)) return {};
  return l;
}

void key2_continental(const World& w, const MlTables& t, int year, const Team* user, pc::Xorshift128& rng, CreationEntrants& out) {
  // Competition_Libertadores_PrepareNext (needs regs 10, 9 and 8): BuildByKind types 3 and 4 (ml/creation_continental.h)
  if (reg_of(w, 8) && reg_of(w, 9) && reg_of(w, 10))
    for (const ContinentalList& cl : creation_libertadores(w, t, rng, &out.lists)) store_continental(cl, out);
  // Reg 106 (Competition_Season_Dec31StepA: 2020 in ML modes 0x13 and 0x14, when its +0x304 bit 8 is clear)
  const auto* r106 = reg_of(w, 106);
  if (year != 2020 || !r106 || (r106->w304 >> 8 & 1)) return;
  auto l = reg106_first_list(w, t, user, rng);
  if (l.empty()) return;
  if (!out.lists.count(106)) out.order.push_back(106);
  out.lists[106] = std::move(l);
  out.mode[106] = true;
}

void key4_continental(const World& w, const MlTables& t, pc::Xorshift128& rng, CreationEntrants& out) {
  // FUN_1413636C0 (needs regs 16 and 15; ml/creation_continental.h)
  if (reg_of(w, 15) && reg_of(w, 16)) store_continental(creation_afc(w, t, rng, &out.lists), out);
}

}  // namespace creation_detail

std::vector<int> original_lineup_unported(const World& w, const MlTables& t) {
  std::vector<int> out;
  const Team* user = w.user_team();
  if (w.club_team_lineup || !user) return out;
  const Ctx c(w, t);
  auto first_two = [&](int key) {
    auto l = c.key_handles(key);
    if (l.size() > 2) l.resize(2);
    return contains(l, user->handle);
  };
  if (reg_of(w, 7) && first_two(25)) out.push_back(7);                     // reg 7 (StoreHoldersFromKey key 25)
  return out;
}

namespace {

// RunMLSteps (0x141367290): keys 0 and 1 run Competition_Season_YearTurnStepA for confederation 1, 2 and 3 Competition_Season_Dec31StepA for 5, 4
// Competition_Season_Dec31StepB for 2; -1 for a key without a ported step.
int key_confederation(int key) { return key < 0 ? -1 : key <= 1 ? 1 : key <= 3 ? 5 : key == 4 ? 2 : -1; }

// The part of a key's step before its continental lists, when no league of the key has a finished season: leagues, national cups, super cups.
void store_domestic(Ctx& c, int conf, int key, const std::map<uint32_t, int>& keys, pc::Xorshift128& rng) {
  const World& w = c.w;
  const MlTables& t = c.t;
  const Team* user = w.user_team();
  auto reserve = [&](uint32_t h) { const Team* tm = w.team_of(h); return tm && tm->parent != kInv; };
  // FilterLeaguesByConfederation (0x141365C50) first resets and clears (ResetRegulation, ClearRegulationTeams: list, count, +0x304 bit 8)
  // every league-type regulation of the zone (LeagueRegulationList, periods in 0xF9C2) whose period is not 1, 6 or 11 (mask 0x842).
  for (int r : c.regs(conf, key, [](const World::RegWords& rw) { return is_league_type(period_of(rw)) && !is_league(rw); }))
    c.out.cleared.push_back(r);
  // Leagues (FilterLeaguesByConfederation -> StoreLeagueEntrants): the live list; the user's league through OrderUserLeague.
  const auto leagues = c.regs(conf, key, is_league);
  for (int r : leagues) {
    const auto it = w.reg_teams.find(r);
    if (it == w.reg_teams.end() || it->second.empty()) continue;
    std::vector<uint32_t> l = it->second;
    if (user && contains(l, user->handle)) {
      pc::LeagueOrderQueries q;
      q.is_cpu = [&](uint32_t h) { const Team* tm = w.team_of(h); return !(tm && tm->user); };
      q.related = [&](uint32_t a, uint32_t b) { return pc::is_related(t.competitions.derbies, a, b); };
      q.rival_eligible = [&](uint32_t a, uint32_t b) { return pc::rival_eligible(t.competitions.rivals, a, b); };
      pc::order_user_league(l, q, rng);
    }
    c.store(r, l);
    // A split league (period 11) passes its list to its stage regulation: the period-12 regulation of the same competition (+0x80)
    // (StoreEntrants, probe 59: regs 155, 134, 147).
    if (period_of(*reg_of(w, r)) == 11)
      for (const auto& [id, rw] : w.reg_words) if (period_of(rw) == 12 && rw.kind == reg_of(w, r)->kind) c.store(id, l);
  }
  // National cups (0x141362980 pairs, 0x141364370 lists): each league with the first unused cup of its country.
  std::set<int> used;
  for (int league : leagues) {
    const auto* lr = reg_of(w, league);
    int cup = -1;
    for (int k : c.regs(conf, key, is_cup_row)) if (!used.count(k) && area_of(*reg_of(w, k)) == area_of(*lr)) { cup = k; break; }
    if (cup < 0) continue;
    used.insert(cup);
    std::vector<uint32_t> l;
    if (cup == 59) {
      // Copa Argentina (0x141363B00, taken out of the pairs by 0x141364DE0): without a finished reg 30 the stored reg 30 list, the user's
      // clubs first, then the others by club rank, at most 24 (probes 58 and 59: the pot draw's input order).
      std::vector<uint32_t> cpu;
      for (uint32_t h : c.stored(league)) { const Team* tm = w.team_of(h); (tm && tm->user ? l : cpu).push_back(h); }
      std::stable_sort(cpu.begin(), cpu.end(), [&](uint32_t a, uint32_t b) { return c.rank_of(a) < c.rank_of(b); });
      for (uint32_t h : cpu) if (l.size() < 24) l.push_back(h);
    } else {
      for (int src : {league, lr->below})
        if (src >= 0) for (uint32_t h : c.stored(src)) if (!reserve(h)) l.push_back(h);
    }
    if (l.empty()) continue;
    pc::sort_by_key_desc(l, [&](uint32_t h) { const auto k = keys.find(h); return uint8_t(k == keys.end() ? 0 : k->second); });
    if (const auto tb = t.competitions.pot_tables.find(unsigned(l.size())); tb != t.competitions.pot_tables.end()) pc::draw_pots(l, tb->second, rng);
    c.store(cup, l);
  }
  // National super cups (Competition_Season_StoreSuperCupsFromKeys 0x14135C980, read 2026-11-28): each of the first two clubs of the
  // regulation's entry key is kept when its source regulation's stored entrants (CompetitionTables::supercup_sources; place 0 the league, place
  // 1 the cup) hold it and it is a CPU club (any club in Club Team Lineup), else the place is invalid; two places, reversed in +0x300
  // mode 2; then Competition_SuperCup_FixUpA (both sources valid) or FixUpB (the country's league, FUN_141543150, both places) fill an
  // invalid place through Competition_SuperCup_FillFromRanked; the list is stored (mode 1) only when one of them leaves both places valid.
  for (int r : c.regs(conf, key, [](const World::RegWords& rw) { return period_of(rw) == 3; })) {
    const auto keyl = c.key_handles(c.entry_key(r));
    const auto src = t.competitions.supercup_sources.find(r);
    if (src == t.competitions.supercup_sources.end()) { c.out.issues.push_back("super cup " + std::to_string(r) + ": no source regulations"); continue; }
    const int srcs[2] = {src->second.first, src->second.second};
    auto eligible = [&](uint32_t h) { const Team* tm = w.team_of(h); return w.club_team_lineup || !(tm && tm->user); };
    std::vector<uint32_t> l;
    for (size_t i = 0; i < 2 && i < keyl.size(); ++i) {
      uint32_t found = kInv;
      for (uint32_t e : c.stored(srcs[i]))
        if ((e == kInv || eligible(e)) && (e >> 14) == (keyl[i] >> 14)) { found = e; break; }
      l.push_back(found);
    }
    while (l.size() < 2) l.push_back(kInv);
    if ((reg_of(w, r)->w300 & 0xE0000000u) == 0x40000000u) std::swap(l[0], l[1]);
    // Competition_SuperCup_FillFromRanked (0x14135D3C0): each invalid place takes the first club of its source's stored entrants, after
    // Competition_TeamList_SortByClubRank's exchange sort (ascending club-ranking position, clubs without one last), that is eligible and
    // not in the list yet; true when both places are valid
    auto fill = [&](const int (&from)[2]) {
      for (size_t i = 0; i < 2; ++i) {
        if (l[i] != kInv) continue;
        std::vector<uint32_t> ents = c.stored(from[i]);
        for (size_t a = 0; a < ents.size(); ++a)
          for (size_t b = a + 1; b < ents.size(); ++b)
            if (c.rank_of(ents[b]) < c.rank_of(ents[a])) std::swap(ents[a], ents[b]);
        for (uint32_t e : ents)
          if ((e == kInv || eligible(e)) && !contains(l, e)) { l[i] = e; break; }
      }
      return l[0] != kInv && l[1] != kInv;
    };
    bool ok = false;
    if (srcs[0] >= 0 && srcs[1] >= 0) ok = fill(srcs);
    if (!ok) {
      // FixUpB: the first league-type regulation with +0x304 top bits 01 in the super cup's country, when the step has stored it
      int lg = -1;
      for (const auto& [id, n] : w.regs)
        if (const auto* rr = reg_of(w, id); rr && is_league_type(period_of(*rr)) && (rr->w304 & 0xC0000000u) == 0x40000000u &&
                                             area_of(*rr) == area_of(*reg_of(w, r))) { lg = id; break; }
      if (lg >= 0 && c.out.lists.count(lg)) { const int both[2] = {lg, lg}; ok = fill(both); }
    }
    if (ok) c.store(r, l);
  }
}

}  // namespace

bool key_leagues_finished(const World& w, const MlTables& t, int key) {
  if (!w.last_results) return true;
  const Ctx c(w, t);
  const auto leagues = c.regs(key_confederation(key), key, is_league);
  return std::all_of(leagues.begin(), leagues.end(), [&](int r) { return w.last_results->count(r) != 0; });
}

CreationEntrants first_season_entrants(const World& w, const MlTables& t, pc::Xorshift128& rng, const std::map<uint32_t, int>& keys,
                                       const std::vector<int>& event_keys) {
  Ctx c(w, t);
  for (const int key : event_keys)
    if (key_confederation(key) >= 0 && !key_leagues_finished(w, t, key)) store_domestic(c, key_confederation(key), key, keys, rng);
  return c.out;
}

CreationEntrants creation_entrants(const World& w, const MlTables& t, pc::Xorshift128& rng, int year, const std::map<uint32_t, int>* keys,
                                   const std::vector<int>& event_keys) {
  Ctx c(w, t);
  std::map<uint32_t, int> own;
  if (!keys) { own = season_team_keys(w, t.development); keys = &own; }
  const Team* user = w.user_team();

  for (const int key : event_keys) {
    const int conf = key_confederation(key);
    if (conf < 0) { c.out.issues.push_back("creation event key " + std::to_string(key) + ": its RunMLSteps step is not ported"); continue; }
    store_domestic(c, conf, key, *keys, rng);
    if (key == 2) creation_detail::key2_continental(w, t, year, user, rng, c.out);
    if (key == 4) creation_detail::key4_continental(w, t, rng, c.out);
    if (key != 0) continue;
    // Reg 7 (0x141360B20): entry key 25 in key order, first two.
    // shortcut: the game keeps only UEFA clubs (0x1415111C0 == 0), drops the user's club while EditData +0x17893F4 is clear (Helper54510)
    // and fills from the club ranking when fewer than two remain; none of these applies to probes 58, 59 and 62 (key 25 = two English
    // clubs, not the user's). The fill is not read: original_lineup_unported reports an Original Lineup user club in these places.
    if (reg_of(w, 7)) {
      std::vector<uint32_t> l;
      for (uint32_t h : c.key_handles(25)) if (l.size() < 2) l.push_back(h);
      if (l.size() == 2) c.store(7, l);
    }
    // Regs 3, 2, 5 (BuildByKind types 0, 1, 2); reg 2 is drawn (DrawByRegulation: Random_ShuffleTeams) and split into its tie children.
    for (int type = 0; type < 3; ++type) {
      const int r = kQualTarget[type];
      if (!reg_of(w, r)) continue;
      auto l = creation_detail::uefa_list(w, t, type, c.out.lists);
      if (r == 2) pc::shuffle_teams(l, rng);
      c.store(r, l, r == 2);  // BuildByKind: mode 1 for the drawn qual types (1, 4, 7) and type 8, else 0; reg 2's ties take their pairs
    }
    // Regs 105 and 107 (YearRoutine, 2020 only, neither +0x304 bit 8): DrawRegulation69Pool, then the two-group deal.
    // Eligibility: Competition_Team_IccEligible (ml::icc_eligible).
    // The ICC_SelectEntrants branch (0x144B39840: the regulations have runtime objects) does not apply at creation (probe 59: none).
    const auto* r105 = reg_of(w, 105);
    const auto* r107 = reg_of(w, 107);
    if (year == 2020 && r105 && r107 && !(r105->w304 >> 8 & 1) && !(r107->w304 >> 8 & 1)) {
      auto eligible = [&](uint32_t h) { return icc_eligible(w, t.competitions, h); };
      int key = c.entry_key(105);
      if (key >= 0x7B) key = 7;
      const std::vector<uint32_t> pool = c.key_handles(key);
      const size_t n = size_t(r105->w30c & 0x7F) + size_t(r107->w30c & 0x7F);
      const uint32_t u = user && eligible(user->handle) ? user->handle : kInv;
      std::vector<uint32_t> records;
      for (const Team& tm : w.teams) records.push_back(tm.handle);
      auto drawn = pc::draw_reg69_pool(pool, u, n, rng, eligible, &records);
      // FUN_1413624C0 (mode 1) when the pool is short; still short, the routine returns before the deal and stores nothing
      if (drawn.size() < n && !fill_short_list(w, t.competitions, drawn, n, 1)) continue;
      const auto dealt = pc::deal_by_association(drawn, 2, [&](uint32_t h) { const Team* tm = w.team_of(h); return int32_t(tm ? tm->country : -1); }, rng);
      std::vector<uint32_t> a, b;
      pc::store_reg69_groups(dealt, a, b);
      c.store(105, a);
      c.store(107, b);
    }
  }
  return c.out;
}

}  // namespace pes::ml
