#include "ml/creation_entrants.h"

#include <algorithm>
#include <set>

#include "competition/derby.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"

namespace pes::ml {
using namespace season_detail;
namespace pc = pes::competition;

namespace {

bool is_league(const World::RegWords& r) { const int p = period_of(r); return p == 1 || p == 6 || p == 11; }
bool is_cup(const World::RegWords& r) { const int p = period_of(r); return p == 2 || p == 16 || p == 17; }  // 0x1414CCC00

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
  int entry_key(int reg) const { const auto* row = t.kickoff.find(reg); return row ? row->key : 0x7B; }  // Competition_Regulation_EntryKey
  static int zone_of(const std::map<int, int>& m, int k) { const auto it = m.find(k); return it == m.end() ? 5 : it->second; }
  // The regulation table's ids in table order that pass `f`, belong to confederation `conf` and lie in the zone of event key `key`
  // (FilterLeaguesByConfederation: FUN_141576140(CountryIndex) == FUN_14157F6F0(key); regulation 99 counts as zone 0); key < 0: any zone.
  template <class F> std::vector<int> regs(int conf, int key, F f) const {
    std::vector<int> v;
    for (const auto& [id, n] : w.regs)
      if (const auto* r = reg_of(w, id); r && conf_of(*r) == conf && f(*r) &&
          (key < 0 || regulation_zone(w, t, id) == zone_of(t.key_zone, key)))
        v.push_back(id);
    return v;
  }
  const std::vector<uint32_t>& stored(int reg) const { static const std::vector<uint32_t> none; const auto it = out.lists.find(reg); return it == out.lists.end() ? none : it->second; }
  void store(int reg, std::vector<uint32_t> l, bool mode = true) {
    if (!out.lists.count(reg)) out.order.push_back(reg);
    out.lists[reg] = std::move(l);
    out.mode[reg] = mode;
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
constexpr size_t kQualSize[3] = {24, 16, 40};  // BuildByKind's cut (0x18, 0x10, 0x28)

}  // namespace

namespace creation_detail {

std::vector<uint32_t> uefa_list(const World& w, const MlTables& t, int type, const std::vector<uint32_t>& placed, const std::vector<uint32_t>& holders) {
  const Ctx c(w, t);
  const int first = type == 2 ? 24 : 23, second = type == 2 ? 23 : 24;  // TieredByRank: keys 0x17 / 0x18, swapped for the EL
  const int target = kQualTarget[type];
  auto taken = [&](const std::vector<uint32_t>& l, uint32_t h) { return contains(placed, h) || contains(l, h); };
  std::vector<uint32_t> out;
  // Slot rows of the country (Competition_SlotPick_RowsForCountry 0x1413B7760): rows of the qual type whose regulation is in the country.
  auto rows = [&](int league, int target_reg) {
    int n = 0;
    const auto* lr = reg_of(w, league);
    for (const auto& q : t.qual_slots)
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
  // Helper55750: the kind-0x45 clubs by club rank, first those with team +0x420 bits 26-28 == 1 or bit 25 set, then all; then cut.
  // shortcut: the per-association limit (Helper53890) and the drop of clubs whose association has a league (FUN_1413540D0) are not ported;
  // neither changes probe 58's or 59's lists. Port them with an edited CompetitionEntry capture.
  for (int pass = 0; pass < 2 && out.size() < kQualSize[type]; ++pass) {
    std::vector<uint32_t> pool;
    for (const Team& tm : w.teams)
      if (tm.kind == 0x45 && (pass == 1 || tm.national || tm.pool_first)) pool.push_back(tm.handle);
    for (uint32_t h : tiered(c, pool, first, second)) {
      if (out.size() >= kQualSize[type]) break;
      if (!taken(out, h)) out.push_back(h);
    }
  }
  if (out.size() > kQualSize[type]) out.resize(kQualSize[type]);
  return out;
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
  for (const auto& [id, rw] : w.reg_words)
    if (period_of(rw) == 3 && first_two(c.entry_key(id))) out.push_back(id);  // the national super cups (StoreSuperCupsFromKeys)
  if (reg_of(w, 7) && first_two(25)) out.push_back(7);                     // reg 7 (StoreHoldersFromKey key 25)
  return out;
}

CreationEntrants creation_entrants(const World& w, const MlTables& t, pc::Xorshift128& rng, int year, const std::map<uint32_t, int>* keys) {
  Ctx c(w, t);
  std::map<uint32_t, int> own;
  if (!keys) { own = season_team_keys(w, t); keys = &own; }
  const Team* user = w.user_team();
  auto reserve = [&](uint32_t h) { const Team* tm = w.team_of(h); return tm && tm->parent != kInv; };

  for (const auto [conf, key] : {std::pair{1, 0}, std::pair{5, 3}}) {  // key 0: YearTurnStepA (UEFA), key 3: Dec31StepA (CONMEBOL)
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
        q.related = [&](uint32_t a, uint32_t b) { return pc::is_related(t.derbies, a, b); };
        q.rival_eligible = [&](uint32_t a, uint32_t b) { return pc::rival_eligible(t.rivals, a, b); };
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
      for (int k : c.regs(conf, key, is_cup)) if (!used.count(k) && area_of(*reg_of(w, k)) == area_of(*lr)) { cup = k; break; }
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
      pc::sort_by_key_desc(l, [&](uint32_t h) { const auto k = keys->find(h); return uint8_t(k == keys->end() ? 0 : k->second); });
      if (const auto tb = t.pot_tables.find(unsigned(l.size())); tb != t.pot_tables.end()) pc::draw_pots(l, tb->second, rng);
      c.store(cup, l);
    }
    // National super cups (0x14135C980): the regulation's entry key, first two, reversed in +0x300 mode 2.
    // shortcut: the check of each club against its source regulation's entrants (FUN_141544680 table) and the fix-ups 0x14135D1A0 /
    // 0x14135C4F0 for a missing club are not ported; every key club is present in probes 58 and 59.
    for (int r : c.regs(conf, key, [](const World::RegWords& rw) { return period_of(rw) == 3; })) {
      auto l = c.key_handles(c.entry_key(r));
      if (l.size() < 2) continue;
      l.resize(2);
      if ((reg_of(w, r)->w300 & 0xE0000000u) == 0x40000000u) std::swap(l[0], l[1]);
      c.store(r, l);
    }
    if (conf != 1) continue;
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
    std::vector<uint32_t> placed;
    for (int type = 0; type < 3; ++type) {
      const int r = kQualTarget[type];
      if (!reg_of(w, r)) continue;
      auto l = creation_detail::uefa_list(w, t, type, placed, c.stored(7));
      placed.insert(placed.end(), l.begin(), l.end());
      if (r == 2) pc::shuffle_teams(l, rng);
      c.store(r, l, r == 2);  // BuildByKind: mode 1 for the drawn qual types (1, 4, 7) and type 8, else 0
      if (r == 2)
        for (const auto& [id, rw] : w.reg_words) {
          const size_t slot = size_t(id >> 10);
          if ((id & 0x3FF) == 2 && slot >= 1 && l.size() >= 2 * slot) c.store(id, {l[2 * slot - 2], l[2 * slot - 1]});
        }
    }
    // Regs 105 and 107 (YearRoutine, 2020 only, neither +0x304 bit 8): DrawRegulation69Pool, then the two-group deal.
    // Eligibility, Competition_Team_IccEligible (0x1415773E0, read 2026-11-22): the club's league regulation (the first in table order with
    // period 1, 6, 11 or 49 whose live list holds it, Competition_Team_FirstLeagueRegulation) has a country index other than 0 and 0x1D, in
    // zone 0 or 3. shortcut: the game also passes every club when EditData +0x1787B58 == 0x56 (no World field; 0xFFFFFFFF in probes 58-60).
    // The ICC_SelectEntrants branch (0x144B39840: the regulations have runtime objects) does not apply at creation (probe 59: none).
    const auto* r105 = reg_of(w, 105);
    const auto* r107 = reg_of(w, 107);
    if (year == 2020 && r105 && r107 && !(r105->w304 >> 8 & 1) && !(r107->w304 >> 8 & 1)) {
      auto eligible = [&](uint32_t h) {
        const int id = first_league_regulation(w, h);
        if (id < 0) return false;
        const int a = area_of(*reg_of(w, id));
        if (a == 0 || a == 0x1D) return false;
        const int z = Ctx::zone_of(t.area_zone, a);
        return z == 0 || z == 3;
      };
      int key = c.entry_key(105);
      if (key >= 0x7B) key = 7;
      const std::vector<uint32_t> pool = c.key_handles(key);
      const size_t n = size_t(r105->w30c & 0x7F) + size_t(r107->w30c & 0x7F);
      const uint32_t u = user && eligible(user->handle) ? user->handle : kInv;
      auto drawn = pc::draw_reg69_pool(pool, u, n, rng, eligible);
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
