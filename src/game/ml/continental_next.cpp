#include "ml/continental_next.h"

#include <algorithm>
#include <map>
#include <set>

namespace pes::ml {
namespace {

constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
constexpr int kLibPoolKey = 73, kLibTierKey1 = 26, kLibTierKey2 = 28, kAfcPoolKey = 30, kLibertadoresReg = 10;

int area_of(const World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  return it == w.reg_words.end() ? -1 : int(it->second.w30c >> 7 & 0x3F);
}
int period_of(const World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  return it == w.reg_words.end() ? -1 : int(it->second.w308 >> 23 & 0x3F);
}
int conf_of(const World& w, int reg) {
  const auto it = w.reg_words.find(reg);
  return it == w.reg_words.end() ? -1 : int(it->second.w300 >> 25 & 0xF);
}

// Clubs of a league regulation, best first. Period 6 (the year's aggregate, regs 51 and 119) has no matches of its own:
// its table is that of its period-7 and 8 regulations of the same area. shortcut: a league with fewer than half its
// matches played gives its live team list in stored order (Argentina in December 2021: 48 of 276 played). The game
// branches on FUN_141546c70 (competition complete) between the final table (FUN_141356ba0) and the entrant list
// (Competition_NextList_Helper57470, which sorts by club rank within entry-key tiers). Replacing the half rule by
// "incomplete" or by club rank each broke probe 45's AFC or reg 9 list, so the fitted rule stays until the entrant
// path (FUN_141352830 callees FUN_141354510 / FUN_141553890) is read.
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
  if (pm.size() * 2 < total) {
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

// The slot rows of `target`, in table order, resolved against `taken` (updated). A cup that is not finished has no winner
// yet (Copa Argentina's final is on 3 January): its row is served last by the next unclaimed place of the league of the
// same area (guess; it reproduces Argentina's five places, with the fifth last).
std::vector<Pick> picks_for(const World& w, const MlTables& t, int target, std::set<uint32_t>& taken,
                            const std::map<int, std::vector<uint32_t>>* orders = nullptr, bool replace_taken = true,
                            std::vector<SlotTrace>* trace = nullptr) {
  std::vector<Pick> out;
  std::vector<int> deferred;
  auto note = [&](int src, int pos, uint32_t club, const char* why) { if (trace) trace->push_back({target, src, pos, club, why}); };
  auto league_pick = [&](int reg, size_t first, int pos) {
    const auto given = orders ? orders->find(reg) : std::map<int, std::vector<uint32_t>>::const_iterator{};
    const auto order = orders && given != orders->end() ? given->second : league_order(w, reg);
    size_t i = first;
    while (replace_taken && i < order.size() && taken.count(order[i])) ++i;
    const uint32_t club = i < order.size() && !taken.count(order[i]) ? order[i] : kInv;
    note(reg, pos, club, club != kInv ? "league place" : order.empty() ? "empty: the league has no table (no records or none played)"
                      : i >= order.size() ? "empty: the league has fewer clubs than the place" : "empty: the place is taken and not replaced (shortcut)");
    return club;
  };
  auto add = [&](uint32_t club, int src) {
    if (club == kInv) return;
    taken.insert(club);
    out.push_back({club, src});
  };
  for (const auto& q : t.qual_slots) {
    if (q.target != target) continue;
    if (q.pos == 0) {
      if (!all_played(w, q.reg)) { note(q.reg, 0, kInv, "cup unfinished or without records: served by the league's next place"); deferred.push_back(q.reg); continue; }
      const uint32_t club = cup_winner(w, q.reg);
      if (club != kInv && taken.count(club) && replace_taken && (target == 5 || target == 8 || target == 9)) { note(q.reg, 0, club, "cup winner already placed: served by the league's next place"); deferred.push_back(q.reg); continue; }  // the EL (a cup winner already in the CL) and the Libertadores (Copa Argentina's winner also placed by the league): served by the league's next place; FINDINGS 2026-11-08 (probable, one capture: a taken club is replaced by the next place of its league)
      note(q.reg, 0, club != kInv && !taken.count(club) ? club : kInv, club == kInv ? "empty: the cup has no winner" : taken.count(club) ? "empty: cup winner already placed and not replaced (shortcut)" : "cup winner");
      add(club != kInv && !taken.count(club) ? club : kInv, q.reg);  // shortcut: the CL qualifiers (targets 2 and 3) do not replace a duplicate (the rule is unknown there)
    } else if (q.pos >= 13) {
      add(league_pick(q.reg, size_t(q.pos - 13), q.pos), q.reg);
    } else {
      note(q.reg, q.pos, kInv, "empty: slot position not modelled (neither cup winner 0 nor league place 13 and up)");
    }
  }
  for (int cup : deferred) {
    int league = -1;
    for (const auto& [id, rv] : w.reg_words)
      if (id != cup && area_of(w, id) == area_of(w, cup) && conf_of(w, id) == conf_of(w, cup) && (period_of(w, id) == 1 || period_of(w, id) == 6 || (orders && period_of(w, id) == 11)) && (league < 0 || id < league)) league = id;
    if (league >= 0) add(league_pick(league, 0, 13), cup);
    else note(cup, 0, kInv, "empty: no league of the cup's area to serve it");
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
                                      std::set<uint32_t>& taken, bool replace_taken, std::vector<SlotTrace>* trace) {
  auto picks = picks_for(w, t, target, taken, orders, replace_taken, trace);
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
