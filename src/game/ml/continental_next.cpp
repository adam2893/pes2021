#include "ml/continental_next.h"

#include <algorithm>
#include <array>
#include <map>
#include <set>

#include "ml/creation_continental.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
constexpr int kLibertadoresReg = 10;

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
// The result record is that of the league's last finished season (World::last_results), whose order the live list still has at its top. A league
// that has never finished in the career has none: league_unranked, and picks_for gives it the rule of Helper57470.
std::vector<int> league_parts(const World& w, int reg) {  // the regulation and, for a period-6 aggregate, its parts
  std::vector<int> regs{reg};
  if (period_of(w, reg) == 6)
    for (const auto& [id, rv] : w.reg_words)
      if (id != reg && (period_of(w, id) == 7 || period_of(w, id) == 8) && area_of(w, id) == area_of(w, reg)) regs.push_back(id);
  return regs;
}
bool has_records(const World& w, int reg) {
  const std::vector<int> regs = league_parts(w, reg);
  return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return std::find(regs.begin(), regs.end(), m.reg) != regs.end(); });
}
// A World from a capture does not know its finished seasons: there a league with records counts as having one.
bool league_unranked(const World& w, int reg) {
  if (regulation_complete(w, reg)) return false;
  return w.last_results ? !w.last_results->count(reg) : !has_records(w, reg);
}
std::vector<uint32_t> league_order(const World& w, int reg) {
  if (!regulation_complete(w, reg)) {
    const auto it = w.reg_teams.find(reg);
    return it == w.reg_teams.end() ? std::vector<uint32_t>{} : it->second;
  }
  std::vector<uint32_t> out;
  for (const auto& r : reg_table(w, reg)) out.push_back(r.team);  // period 6: the slots take the period-7 and 8 results (parent write)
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
                            const std::map<int, std::vector<uint32_t>>* orders = nullptr, std::vector<SlotTrace>* trace = nullptr,
                            bool before_playoffs = false) {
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
  std::set<int> unranked;  // Helper57470 serves all rows of their country at once
  for (const auto& q : t.competitions.qual_slots) {
    if (q.target != target) continue;
    if (before_playoffs && period_of(w, q.reg) == 23) { note(q.reg, q.pos, kInv, "left out: the play-off is being set up"); continue; }
    const int home = area_league(w, q.reg, true);
    if (home < 0) { note(q.reg, q.pos, kInv, "not a slot row: no league in the source's area (holder rule)"); continue; }
    if (!(orders && orders->count(home)) && league_unranked(w, home)) { unranked.insert(home); continue; }
    if (q.pos == 0) {
      const bool finished = all_played(w, q.reg);
      if (!finished && !w.last_results) { note(q.reg, 0, kInv, "cup unfinished or without records: served by the league's next place"); deferred.push_back(q.reg); continue; }
      std::array<uint32_t, 2> clubs{kInv, kInv};  // an unfinished cup's places come from its last finished season
      if (finished) clubs = {cup_winner(w, q.reg), cup_runner_up(w, q.reg)};
      else if (const auto last = w.last_results->find(q.reg); last != w.last_results->end()) clubs = last->second;
      const uint32_t club = clubs[0];
      if (club == kInv) { note(q.reg, 0, kInv, "empty: the cup has no winner"); continue; }
      if (!taken.count(club)) { note(q.reg, 0, club, "cup winner"); add(club, q.reg); continue; }
      const int per = period_of(w, q.reg);
      const uint32_t second = per == 2 || per == 16 || per == 17 ? clubs[1] : kInv;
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
  static const std::map<int, int> kType = {{3, 0}, {2, 1}, {5, 2}, {9, 3}, {8, 4}, {15, 7}};
  for (int league : unranked)
    for (uint32_t club : unplayed_league_picks(w, t, league, kType.at(target), {}, {taken.begin(), taken.end()})) {
      note(league, 13, club, "league without a table: entry list by tier and club rank");
      add(club, league);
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

}  // namespace

LibertadoresNext next_libertadores(const World& w, const MlTables& t) {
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
  // Reg 9 is complete and stored before reg 8 is picked (BuildByKind types 3 and 4).
  std::map<int, std::vector<uint32_t>> step;
  complete_continental_list(w, t, 3, true, step, groups);
  step[9] = groups;
  taken.insert(groups.begin(), groups.end());
  out.playoff = ordered(picks_for(w, t, 8, taken));
  complete_continental_list(w, t, 4, true, step, out.playoff);
  out.groups = std::move(groups);
  return out;
}

std::vector<uint32_t> slot_qualifiers(const World& w, const MlTables& t, int target, const std::map<int, std::vector<uint32_t>>* orders,
                                      std::set<uint32_t>& taken, std::vector<SlotTrace>* trace, bool before_playoffs) {
  auto picks = picks_for(w, t, target, taken, orders, trace, before_playoffs);
  std::stable_sort(picks.begin(), picks.end(), [&](const Pick& a, const Pick& b) { return cluster_of(w, a.src) < cluster_of(w, b.src); });
  std::vector<uint32_t> r;
  for (const Pick& k : picks) r.push_back(k.club);
  return r;
}

std::vector<uint32_t> next_afc(const World& w, const MlTables& t) {
  std::set<uint32_t> taken;
  std::vector<uint32_t> list = slot_qualifiers(w, t, 15, nullptr, taken);
  complete_afc_list(w, t, true, {}, list);
  return list;
}

}  // namespace pes::ml
