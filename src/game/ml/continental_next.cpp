#include "ml/continental_next.h"

#include <algorithm>
#include <map>
#include <set>

#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
constexpr int kLibPoolKey = 73, kLibTierKey1 = 26, kLibTierKey2 = 28, kAfcPoolKey = 30, kLibertadoresReg = 10;

// The regulation's field, -1 when it has no words.
int area_of(const World& w, int reg) { const auto* r = reg_of(w, reg); return r ? pes::ml::area_of(*r) : -1; }
int period_of(const World& w, int reg) { const auto* r = reg_of(w, reg); return r ? pes::ml::period_of(*r) : -1; }
int conf_of(const World& w, int reg) { const auto* r = reg_of(w, reg); return r ? pes::ml::conf_of(*r) : -1; }

// Clubs of a league regulation, best first, as Competition_NextList_FinalTablePicks (0x141356BA0) reads them. SlotPicks (0x1413561F0,
// read 2026-12-02) sends a league there when it is complete (Competition_Regulation_IsComplete) or has a runtime result record
// (Competition_Regulation_Flag90750); only a league with neither takes Helper57470's entry-key and club-rank order (creation).
//  * complete: the final table. Period 6 (the year's aggregate, regs 51 and 119) has no matches of its own: its table is that of its
//    period-7 and 8 regulations of the same area.
//  * not complete: the live team list in stored order (probe 45, 12 December 2021: Argentina's reg 30, 60 of 276 played, gives
//    138 1239 139 5046 1241 to reg 9 and 1929 to reg 8, the first six of its live list; neither its current table nor Helper57470's
//    tiered rank order gives them).
// shortcut: every in-season league is taken to hold a runtime record (Flag90750 set), so the Helper57470 branch is not modelled here.
// Upgrade when a capture shows an unfinished league without one (a league whose season has not started at a December build).
std::vector<uint32_t> league_order(const World& w, int reg) {
  std::vector<int> regs{reg};
  if (period_of(w, reg) == 6)
    for (const auto& [id, rv] : w.reg_words)
      if (id != reg && (period_of(w, id) == 7 || period_of(w, id) == 8) && area_of(w, id) == area_of(w, reg)) regs.push_back(id);
  std::vector<pes::competition::PlayedMatch> pm;
  size_t total = 0;
  for (const Match& m : w.matches) {
    if (std::find(regs.begin(), regs.end(), m.reg) == regs.end()) continue;
    ++total;
    if ((m.played || m.recorded) && m.home != kInv && m.away != kInv) pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
  }
  if (total == 0) return {};
  if (!regulation_complete(w, reg).value_or(false)) {
    const auto it = w.reg_teams.find(reg);
    return it == w.reg_teams.end() ? std::vector<uint32_t>{} : it->second;
  }
  const auto rw = w.reg_words.find(reg);
  std::vector<uint32_t> out;
  for (const auto& r : pes::competition::league_table(pm, rw != w.reg_words.end() && (rw->second.w30c >> 8 & 0xF) == 2)) out.push_back(r.team);
  return out;
}

struct Pick { uint32_t club = kInv; int src = 0; };

bool all_played(const World& w, int reg) {
  bool any = false;
  for (const Match& m : w.matches)
    if (m.reg == reg) { any = true; if (!(m.played || m.recorded)) return false; }
  return any;
}

// The league of a source regulation's area and confederation (period 1 or 6, or 11 for the split leagues of the 1 July build),
// lowest id; -1 when the area has none.
int area_league(const World& w, int reg, bool split) {
  int league = -1;
  for (const auto& [id, rv] : w.reg_words)
    if (area_of(w, id) == area_of(w, reg) && conf_of(w, id) == conf_of(w, reg) &&
        (period_of(w, id) == 1 || period_of(w, id) == 6 || (split && period_of(w, id) == 11)) && (league < 0 || id < league))
      league = id;
  return league;
}

// The slot rows of `target`, in table order, resolved against `taken` (updated), as Competition_NextList_FinalTablePicks
// (0x141356BA0) and its pick object (vtable 0x1428EF1F8: 0x1413B7B50 rows, 0x1413B80A0 country fill) do. Read 2026-11-18:
//  * a row whose club is free takes it;
//  * a row whose club is taken: a cup winner's row (cup = period 2, 16 or 17; FUN_1414CF180) takes the runner-up when free,
//    otherwise the row adds one to its country's count;
//  * a row without a club (the league is shorter) adds nothing;
//  * after the country's rows, its count is filled by the first free clubs of its league's table.
// The game only walks the countries of its leagues, so rows of a regulation whose area has no league (the holders, regs 4 and 6)
// are not slot rows. A cup that is not finished has no winner yet (Copa Argentina's final is on 3 January): its row is served
// last by the league's next free place (guess, fitted). Read 2026-12-02: PickRows (0x1413B7B50) takes each row's club from
// Competition_Team_AtPosition (0x1415799E0), which for a regulation that is not complete returns the club whose position field in the
// runtime result record equals the row's position (FUN_1415905F0; positions are 0x2B, unset, at creation). A running league's places
// and an unfinished cup's winner row therefore come from positions assigned at run time, not from a table. Probe 45 fits the league's
// live list order for the places; which club holds an unfinished cup's position 0 is not captured (probe 77 dumps the runtime block;
// VM capture queue item 14 for a December build).
std::vector<Pick> picks_for(const World& w, const MlTables& t, int target, std::set<uint32_t>& taken,
                            const std::map<int, std::vector<uint32_t>>* orders = nullptr, std::vector<SlotTrace>* trace = nullptr) {
  std::vector<Pick> out;
  std::vector<int> deferred;
  auto note = [&](int src, int pos, uint32_t club, const char* why) { if (trace) trace->push_back({target, src, pos, club, why}); };
  auto order_of = [&](int reg) {
    const auto given = orders ? orders->find(reg) : std::map<int, std::vector<uint32_t>>::const_iterator{};
    return orders && given != orders->end() ? given->second : league_order(w, reg);
  };
  auto add = [&](uint32_t club, int src) {
    taken.insert(club);
    out.push_back({club, src});
  };
  for (const auto& q : t.qual_slots) {
    if (q.target != target) continue;
    if (area_league(w, q.reg, true) < 0) { note(q.reg, q.pos, kInv, "not a slot row: no league in the source's area (holder rule)"); continue; }
    if (q.pos == 0) {
      if (!all_played(w, q.reg)) { note(q.reg, 0, kInv, "cup unfinished or without records: served by the league's next place"); deferred.push_back(q.reg); continue; }
      const uint32_t club = cup_winner(w, q.reg);
      if (club == kInv) { note(q.reg, 0, kInv, "empty: the cup has no winner"); continue; }
      if (!taken.count(club)) { note(q.reg, 0, club, "cup winner"); add(club, q.reg); continue; }
      const int per = period_of(w, q.reg);
      const uint32_t second = per == 2 || per == 16 || per == 17 ? cup_runner_up(w, q.reg) : kInv;
      if (second != kInv && !taken.count(second)) { note(q.reg, 0, second, "cup winner already placed: the runner-up"); add(second, q.reg); continue; }
      note(q.reg, 0, club, "cup winner already placed: served by the league's next free place");
      deferred.push_back(q.reg);
    } else if (q.pos >= 13) {
      const auto order = order_of(q.reg);
      const size_t i = size_t(q.pos - 13);
      if (i >= order.size()) { note(q.reg, q.pos, kInv, order.empty() ? "empty: the league has no table (no records or none played)" : "empty: the league has fewer clubs than the place"); continue; }
      if (!taken.count(order[i])) { note(q.reg, q.pos, order[i], "league place"); add(order[i], q.reg); continue; }
      note(q.reg, q.pos, order[i], "league place already taken: served by the league's next free place");
      deferred.push_back(q.reg);
    } else {
      note(q.reg, q.pos, kInv, "empty: slot position not modelled (neither cup winner 0 nor league place 13 and up)");
    }
  }
  // The country fill. Served after all rows; the caller's stable sort by source cluster puts each at the end of its country.
  for (int src : deferred) {
    const int league = area_league(w, src, orders);
    if (league < 0) { note(src, 0, kInv, "empty: no league of the source's area to serve it"); continue; }
    uint32_t club = kInv;
    for (uint32_t h : order_of(league)) if (!taken.count(h)) { club = h; break; }
    if (club == kInv) { note(src, 0, kInv, "empty: the league has no free club left"); continue; }
    note(league, 13, club, "country fill: next free place of the league");
    add(club, src);
  }
  return out;
}

// Cluster of a source regulation: the lowest regulation id of the same area and confederation (its league).
int cluster_of(const World& w, int reg) {
  int best = reg;
  for (const auto& [id, rv] : w.reg_words)
    if (area_of(w, id) == area_of(w, reg) && conf_of(w, id) == conf_of(w, reg)) best = std::min(best, id);
  return best;
}

struct Lookup {
  const World& w;
  std::map<uint32_t, uint32_t> handle_of_id;
  std::map<uint32_t, size_t> rank;
  explicit Lookup(const World& world) : w(world) {
    for (const Team& tm : w.teams) handle_of_id[tm.handle >> 14] = tm.handle;
    for (size_t i = 0; i < w.club_ranking.size(); ++i) rank.emplace(w.club_ranking[i], i + 1);
  }
  size_t rank_of(uint32_t h) const { const auto it = rank.find(h); return it == rank.end() ? SIZE_MAX : it->second; }
  // Key list as handles. The game (FUN_141352830, read) splits the candidates into three tiers, the members of entry key
  // `first` (26 for the Libertadores), then of `second` (28), then the rest, and sorts each tier by club rank.
  std::vector<uint32_t> pool(int key, int first = -1, int second = -1) const {
    std::vector<uint32_t> out;
    const auto it = w.entry_keys.find(key);
    if (it == w.entry_keys.end()) return out;
    for (uint32_t id : it->second) {
      const auto h = handle_of_id.find(id);
      if (h != handle_of_id.end()) out.push_back(h->second);
    }
    auto in_key = [&](int k, uint32_t h) {
      const auto e = w.entry_keys.find(k);
      return e != w.entry_keys.end() && std::find(e->second.begin(), e->second.end(), h >> 14) != e->second.end();
    };
    auto tier = [&](uint32_t h) { return in_key(first, h) ? 0 : in_key(second, h) ? 1 : 2; };
    std::stable_sort(out.begin(), out.end(), [&](uint32_t a, uint32_t b) { return rank_of(a) < rank_of(b); });
    std::stable_sort(out.begin(), out.end(), [&](uint32_t a, uint32_t b) { return tier(a) < tier(b); });
    return out;
  }
};

}  // namespace

LibertadoresNext next_libertadores(const World& w, const MlTables& t) {
  const Lookup lk(w);
  LibertadoresNext out;
  std::set<uint32_t> taken;
  std::vector<uint32_t> groups;
  const uint32_t holder = cup_winner(w, kLibertadoresReg);
  if (holder != kInv) { groups.push_back(holder); taken.insert(holder); }
  auto ordered = [&](std::vector<Pick> p) {
    std::stable_sort(p.begin(), p.end(), [&](const Pick& a, const Pick& b) { return cluster_of(w, a.src) < cluster_of(w, b.src); });
    std::vector<uint32_t> r;
    for (const Pick& k : p) r.push_back(k.club);
    return r;
  };
  for (uint32_t h : ordered(picks_for(w, t, 9, taken))) groups.push_back(h);
  for (uint32_t h : ordered(picks_for(w, t, 8, taken))) out.playoff.push_back(h);
  // The pool fills reg 9 to 28: best club rank first, at most two clubs per association key, counting the clubs already in.
  std::map<int32_t, int> per_assoc;
  for (uint32_t h : groups) ++per_assoc[association_key(w, h)];
  for (uint32_t h : lk.pool(kLibPoolKey, kLibTierKey1, kLibTierKey2)) {
    if (groups.size() >= 28) break;
    if (taken.count(h) || std::find(out.playoff.begin(), out.playoff.end(), h) != out.playoff.end()) continue;
    const int32_t a = association_key(w, h);
    if (per_assoc[a] >= 2) continue;
    ++per_assoc[a];
    groups.push_back(h);
  }
  out.groups = std::move(groups);
  return out;
}

std::vector<uint32_t> slot_qualifiers(const World& w, const MlTables& t, int target, const std::map<int, std::vector<uint32_t>>* orders,
                                      std::set<uint32_t>& taken, std::vector<SlotTrace>* trace) {
  auto picks = picks_for(w, t, target, taken, orders, trace);
  std::stable_sort(picks.begin(), picks.end(), [&](const Pick& a, const Pick& b) { return cluster_of(w, a.src) < cluster_of(w, b.src); });
  std::vector<uint32_t> r;
  for (const Pick& k : picks) r.push_back(k.club);
  return r;
}

std::vector<uint32_t> entry_pool(const World& w, int key) {
  return Lookup(w).pool(key);
}

std::vector<uint32_t> next_afc(const World& w, const MlTables& t) {
  const Lookup lk(w);
  std::set<uint32_t> taken;
  std::vector<uint32_t> half[2];  // 0 = west, 1 = east
  for (const Pick& p : picks_for(w, t, 15, taken)) half[area_of(w, p.src) == 24 ? 0 : 1].push_back(p.club);
  for (auto& h : half) std::stable_sort(h.begin(), h.end(), [&](uint32_t a, uint32_t b) { return lk.rank_of(a) < lk.rank_of(b); });
  static const std::set<int> kWest = {0xB, 0xC, 0x1E, 0x1F, 0x25, 0xF0};  // Iran, Iraq, Qatar, Saudi Arabia, UAE, Uzbekistan
  for (uint32_t h : lk.pool(kAfcPoolKey)) {
    if (taken.count(h)) continue;
    const Team* tm = w.team_of(h);
    const int side = tm && kWest.count(tm->country) ? 0 : 1;
    if (half[side].size() < 16) half[side].push_back(h);
  }
  std::vector<uint32_t> out = half[0];
  out.insert(out.end(), half[1].begin(), half[1].end());
  return out;
}

}  // namespace pes::ml
