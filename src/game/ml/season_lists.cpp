// Season builds, part 2 (split from season_build.cpp 2026-11-22, no behaviour change): the list rules, the fill order and the draws.
#include "ml/season_build.h"
#include "ml/season_detail.h"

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
#include "team/rating.h"

namespace pes::ml {
using namespace season_detail;
namespace {
// Promotion pairs: upper league, lower league, clubs moving, promotion playoff regulation (0 = none). The counts are read
// off probe 47 (one switch); the lower league is checked against the upper's +0x7E ("division below") word.
struct Pair { int upper, lower, moving, playoff; };
// The last pair is a calendar-year league pair (probe 45, 1 January 2022 build: the bottom 4 of reg 29 go down, the top 4 of reg 163 come up).
constexpr Pair kPairs[] = {{17, 79, 3, 83}, {18, 82, 3, 85}, {19, 80, 3, 84}, {20, 81, 2, 0}, {29, 163, 4, 0}};

}  // namespace

namespace season_detail {
}  // namespace season_detail

int team_rating_value(const World& w, const MlTables& t, const Team& tm) {
  std::vector<uint8_t> r;
  for (uint32_t idx : tm.roster) {
    if (w.players[idx].w13c >> 26 & 1) continue;  // a player flagged to retire does not count (probe 48: 13 of 13 cup sorts with this, 3 without)
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
    r.push_back(uint8_t(pes::team::player_rating(g, t.rating)));
  }
  return pes::team::team_rating(r);
}

std::map<uint32_t, int> season_team_keys(const World& w, const MlTables& t) {
  std::map<uint32_t, int> keys;
  for (const Team& tm : w.teams) keys[tm.handle] = team_rating_value(w, t, tm);
  return keys;
}

namespace season_detail {
// The draws of the build, in the order the game fills the regulations (probe 48, the 364 Random_ShuffleTeams draws: the user league
// 18 + Below(5), the cups 23..28, 53, 122..142 as sorted pots of 4, the CL qualifiers 16, the cup of reg 59 last). `keys` are the team
// ratings the cup sort uses (the game's are the pre-development ones); computed from the world when null.
void draw_lists(const World& w, const MlTables& t, std::map<int, std::vector<uint32_t>>& out, Xorshift128& rng, const std::map<uint32_t, int>* keys, bool calendar,
                const std::map<int, std::vector<uint32_t>>* final_lists) {
  std::map<uint32_t, int> own;
  if (!keys) { own = season_team_keys(w, t); keys = &own; }
  std::vector<int> ids;
  for (const auto& [id, l] : out) ids.push_back(id);
  const Team* u = w.user_team();
  for (int r : fill_order(w, ids, calendar)) {
    if (final_lists && final_lists->count(r)) continue;  // a list the caller gives as the game's final order is not drawn again
    auto& l = out[r];
    const World::RegWords& rw = *reg_of(w, r);
    // The 1 January build does not shuffle the user's league: probe 45 (the user's club is in reg 29 or 163) shows the lists in table order, exactly as the rules give them.
    if (rw.type == 1 && u && contains(l, u->handle) && !calendar) {
      pes::competition::LeagueOrderQueries q;
      q.is_cpu = [&](uint32_t h) { const Team* tm = w.team_of(h); return !(tm && tm->user); };
      q.related = [&](uint32_t a, uint32_t b) { return pes::competition::is_related(t.derbies, a, b); };
      q.rival_eligible = [&](uint32_t a, uint32_t b) { return pes::competition::rival_eligible(t.rivals, a, b); };
      pes::competition::order_user_league(l, q, rng);
    } else if (rw.type == 3 && period_of(rw) == 2) {
      // The entrants are the feeder lists as they stand now (the user's league is already ordered), joined in id order.
      std::vector<uint32_t> joined;
      for (const auto& [id, c] : w.reg_words)
        if (id != r && is_feeder(c) && area_of(c) == area_of(rw) && conf_of(c) == conf_of(rw) && out.count(id))
          joined.insert(joined.end(), out[id].begin(), out[id].end());
      if (!joined.empty()) l = joined;
      pes::competition::sort_by_key_desc(l, [&](uint32_t h) { const auto it = keys->find(h); return uint8_t(it == keys->end() ? 0 : it->second); });
      if (const auto tb = t.pot_tables.find(unsigned(l.size())); tb != t.pot_tables.end()) pes::competition::draw_pots(l, tb->second, rng);
    } else if (r == 2) {
      pes::competition::shuffle_teams(l, rng);
    }
  }
}

// The regulations of the 1 January build: the year-turn events' include entries that the continental builder does not file (regs 8, 9, 15 and their
// children come from the 5 / 12 / 31 December lists).
std::vector<int> calendar_build_regs(const World& w, const MlTables& t) {
  std::vector<int> regs;
  for (int r : t.year_turn_regs) {
    const int base = r & 0x3FF;
    if (base == 8 || base == 9 || base == 15 || !reg_of(w, r) || std::find(regs.begin(), regs.end(), r) != regs.end()) continue;
    regs.push_back(r);
  }
  return regs;
}

std::map<int, std::vector<uint32_t>> derive_lists(const World& w, const MlTables& t, const std::vector<int>& regs, std::vector<SlotTrace>* trace) {
  std::map<int, std::vector<uint32_t>> out;
  auto in_set = [&](int r) { return std::find(regs.begin(), regs.end(), r) != regs.end(); };

  // Leagues with a division below.
  std::set<int> paired;
  for (const Pair& p : kPairs) {
    const World::RegWords* up = reg_of(w, p.upper);
    if (!in_set(p.upper) || !in_set(p.lower) || !up || up->below != p.lower) continue;
    const auto tu = table_of(w, p.upper), tl = table_of(w, p.lower);
    if (tu.size() <= size_t(p.moving) || tl.size() < size_t(p.moving)) continue;
    std::vector<uint32_t> promoted;
    if (p.playoff) {
      const uint32_t win = cup_winner(w, p.playoff);
      if (win != kInv && contains(tl, win)) promoted.push_back(win);
    }
    for (size_t i = 0; i < tl.size() && promoted.size() < size_t(p.moving); ++i) if (!contains(promoted, tl[i])) promoted.push_back(tl[i]);
    std::vector<uint32_t> nu(tu.rbegin() + p.moving, tu.rend()), nl(tu.rbegin(), tu.rbegin() + p.moving);
    nu.insert(nu.end(), promoted.begin(), promoted.end());
    for (uint32_t h : tl) if (!contains(promoted, h)) nl.push_back(h);
    out[p.upper] = nu;
    out[p.lower] = nl;
    paired.insert(p.upper);
    paired.insert(p.lower);
  }
  // The aggregate of a two-part league (type 5, period 6: regs 51 and 119, parts 166 / 167 and 168 / 169): its own standings (probe 45, 1 January
  // 2022: both lists equal the game's, 20 of 20 places, with the parts' points added), and both parts take the aggregate's order.
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 5 || period_of(rw) != 6) continue;
    std::vector<int> parts;
    for (const auto& [id, c] : w.reg_words) if (c.w76 == r && c.type == 1 && in_set(id)) parts.push_back(id);
    // The aggregate's slots receive every part's results (update_competition_slots, the parent write).
    const std::vector<uint32_t> l = table_of(w, r);
    if (l.empty()) continue;
    out[r] = l;
    for (int part : parts) out[part] = l;
  }
  // Leagues without movement, split leagues and their aggregate twins.
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type == 1 && period_of(rw) == 1 && !paired.count(r)) {
      if (const auto tb = table_of(w, r); !tb.empty()) out[r] = tb;
    } else if (rw.type == 1 && period_of(rw) == 12) {
      // The two group tables (second phase, first-phase results carried), then the clubs outside the groups in table order.
      std::vector<uint32_t> l;
      for (int per : {13, 14})
        for (const auto& [id, c] : w.reg_words)
          if (c.type == 1 && c.kind == rw.kind && period_of(c) == per) {
            for (uint32_t h : table_of(w, id)) l.push_back(h);  // the group's slots hold the carried first-phase points
            break;
          }
      // The clubs outside the group tables (all of them while the second phase is not filed) follow in the league's own order.
      for (uint32_t h : table_of(w, r)) if (!contains(l, h)) l.push_back(h);
      if (!l.empty()) out[r] = l;
    }
  }
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 6) continue;
    for (const auto& [id, c] : w.reg_words) if (c.type == 1 && c.kind == rw.kind && period_of(c) == 12 && out.count(id)) out[r] = out[id];
  }
  // National cups: the entrants are the new lists of the leagues of the same area, joined in id order (probe 48: the 14 cup draws
  // of the switch, 330 draws); the draw itself happens in draw_lists, in fill order.
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 3 || period_of(rw) != 2) continue;
    std::vector<uint32_t> l;
    for (const auto& [id, c] : w.reg_words)
      if (is_feeder(c) && area_of(c) == area_of(rw) && conf_of(c) == conf_of(rw) && out.count(id))
        l.insert(l.end(), out[id].begin(), out[id].end());
    if (l.empty()) if (const auto old = w.reg_teams.find(r); old != w.reg_teams.end()) l = old->second;
    if (!l.empty()) out[r] = l;
  }
  // Super cups (Competition_SuperCup_PickPair 0x14135C730): the winners of the two source regulations; when one club won both, the runner-up of the
  // third takes the last place. An empty place gives no list. The rows are Competition_SuperCup_SourceRegulations' (0x141544680, run under the
  // emulator for every super cup). Reg 131's sources are the two title playoffs of a league played in two parts (regs 160 and 161).
  static constexpr struct { int cup, first, second, runner_up; } kSuperCups[] = {
      {86, 17, 23, 17}, {87, 19, 25, 25}, {88, 20, 26, 20}, {89, 18, 24, 24}, {90, 21, 27, 21}, {91, 22, 28, 28}, {92, 30, 59, 59}, {95, 50, 53, 50},
      {96, 51, 54, 54}, {97, 52, 55, 55}, {128, 115, 122, 122}, {129, 116, 123, 116}, {130, 118, 125, 125}, {131, 160, 161, 161}, {132, 120, 127, 127},
      {165, 162, 164, 164}};
  const auto place = [&](int reg, size_t i) {
    const World::RegWords* c = reg_of(w, reg);
    if (!c) return kInv;
    if (c->type == 3) return i == 0 ? cup_winner(w, reg) : cup_runner_up(w, reg);
    const auto split = out.find(reg);
    const auto table = split != out.end() && (c->type == 6 || period_of(*c) == 12) ? split->second : table_of(w, reg);
    return i < table.size() ? table[i] : kInv;
  };
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 3 || period_of(rw) != 3) continue;
    int first = -1, second = -1, runner_up = -1;
    if (const auto* row = std::find_if(std::begin(kSuperCups), std::end(kSuperCups), [&](const auto& x) { return x.cup == r; }); row != std::end(kSuperCups)) {
      first = row->first, second = row->second, runner_up = row->runner_up;
    } else {  // shortcut: a super cup outside the table (a mod's) takes its area's first league and cup, and the league's runner-up
      for (const auto& [id, c] : w.reg_words) {
        if (area_of(c) != area_of(rw) || conf_of(c) != conf_of(rw)) continue;
        if (c.type == 1 && (period_of(c) == 1 || period_of(c) == 12) && first < 0) first = runner_up = id;
        if (c.type == 3 && period_of(c) == 2 && second < 0) second = id;
      }
    }
    std::vector<uint32_t> l{place(first, 0), place(second, 0)};
    if (l[0] == l[1]) l[1] = place(runner_up, 1);
    if (contains(l, kInv)) continue;
    // Competition_SuperCup_Build (0x14135C400): +0x300 & 0xE0000000 == 0x40000000 (reg 87, Spain) swaps the two places.
    if (rw.w300 >> 29 == 2) std::swap(l[0], l[1]);
    out[r] = l;
  }
  // The CL winner and the EL winner: reg 7 (super cup of the two), reg 1 (Club World Cup, alone until the cup is filed in November).
  if (in_set(7)) if (const uint32_t cl = cup_winner(w, 4), el = cup_winner(w, 6); cl != kInv && el != kInv) out[7] = {cl, el};
  if (in_set(1)) if (const uint32_t cl = cup_winner(w, 4); cl != kInv) out[1] = {cl};
  // CL qualifiers, CL groups and EL: the slot table's picks.
  std::map<int, std::vector<uint32_t>> twins;  // the aggregate twins have no records: their final order is the split league's new list
  for (const auto& [id, l] : out) if (reg_of(w, id)->type == 6) twins[id] = l;
  if (in_set(3) && in_set(2) && in_set(5)) {
    std::set<uint32_t> taken;
    const uint32_t el = cup_winner(w, 6);
    auto fresh_pool = entry_pool(w, 69);  // key 69, best club rank first: filled into the CL groups, then the qualifiers, then the EL
    // The lists are as long as the game's: reg 2 holds its 16 (8 ties), reg 3 the 32 group places (4 per group child) less the 8 qualifier winners, reg 5 the 48 less
    // the 8 CL playoff losers (24 and 40; every list of the game's dumps and of probes 42, 47 and 48 has that size). A list that the slot rows leave short is filled
    // from the pool: on those three references the pool takes exactly the clubs the model's fixed 3 and 3 gave (positions 0 to 2 the groups, 3 to 5 the qualifiers) and
    // the 7th (position 6) is the EL's last club, which the game lists and the old rule lacked (3 of 3). probable for the pool order; inferred: that a hole in a slot
    // row is filled from the same pool (no capture has more than the structural hole of the EL winner's own row). The regulations' own team fields are not used: reg 3's
    // and reg 5's hold the live list length (24 and 40 until the playoff winners are appended, then 32 and 48).
    auto groups_of = [&](int base) { size_t n = 0; for (const auto& [id, c] : w.reg_words) n += id >= 1024 && (id & 0x3FF) == base; return n; };
    const World::RegWords* r2w = reg_of(w, 2);
    const size_t ties = r2w ? size_t(r2w->w308 >> 16 & 0x7F) / 2 : 0;
    const bool counts = ties > 0 && groups_of(3) * 4 > ties && groups_of(5) * 4 > ties;
    const size_t want3 = counts ? groups_of(3) * 4 - ties : 0, want2 = counts ? 2 * ties : 0, want5 = counts ? groups_of(5) * 4 - ties : 0;
    // The holders (Competition_NextList_Helper571C0, read 2026-11-18): after reg 3's slot picks, the CL winner when it is not in the
    // list, otherwise the EL winner when it is not; after reg 2's, the EL winner when no list holds it yet. Both come from reg 7's pair.
    const uint32_t cl = cup_winner(w, 4);
    const bool holders = cl != kInv && el != kInv;
    std::vector<uint32_t> l3 = slot_qualifiers(w, t, 3, &twins, taken, trace);
    if (holders) {
      const uint32_t h = !contains(l3, cl) ? cl : !contains(l3, el) ? el : kInv;
      if (h != kInv) { l3.push_back(h); taken.insert(h); }
    }
    std::vector<uint32_t> l2, l5;
    size_t p = 0;
    auto placed = [&](uint32_t h) { return contains(l3, h) || contains(l2, h) || contains(l5, h); };
    auto top_up = [&](std::vector<uint32_t>& l, size_t want, size_t fixed) {  // `fixed`: the pool places the model took before it knew the counts
      size_t added = 0;
      for (; p < fresh_pool.size() && (counts ? l.size() < want : added < fixed); ++p)
        if (!placed(fresh_pool[p])) { l.push_back(fresh_pool[p]); taken.insert(fresh_pool[p]); ++added; }
    };
    top_up(l3, want3, 3);
    l2 = slot_qualifiers(w, t, 2, &twins, taken, trace);
    if (holders && !taken.count(el)) { l2.push_back(el); taken.insert(el); }
    top_up(l2, want2, 3);
    l5 = slot_qualifiers(w, t, 5, &twins, taken, trace);
    top_up(l5, want5, 0);
    out[3] = l3;
    out[2] = l2;
    out[5] = l5;
  }
  return out;
}

std::map<int, std::vector<uint32_t>> lists_for(const World& w, const MlTables& t, const std::vector<int>& regs, bool calendar, Xorshift128& rng,
                                               const std::map<uint32_t, int>* keys, const std::map<int, std::vector<uint32_t>>& given, bool given_final,
                                               std::vector<SlotTrace>* trace) {
  auto out = derive_lists(w, t, regs, trace);
  for (const auto& [id, l] : given) out[id] = l;
  draw_lists(w, t, out, rng, keys, calendar, given_final ? &given : nullptr);
  return out;
}
}  // namespace season_detail

std::map<int, std::vector<uint32_t>> european_next_lists(const World& w, const MlTables& t) {
  std::vector<int> regs;
  for (int r : t.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
  auto all = derive_lists(w, t, regs, nullptr);
  std::map<int, std::vector<uint32_t>> out;
  for (int r : {3, 2, 5}) if (const auto it = all.find(r); it != all.end()) out[r] = it->second;
  return out;
}

std::map<int, std::vector<uint32_t>> season_lists(const World& w, const MlTables& t, Xorshift128& rng, const std::map<uint32_t, int>* keys,
                                                  const std::map<int, std::vector<uint32_t>>& given, std::vector<SlotTrace>* trace) {
  std::vector<int> regs;
  for (int r : t.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
  return lists_for(w, t, regs, false, rng, keys, given, false, trace);
}

namespace season_detail {
// The order the game fills the regulations in (the order of the SetEntrants calls of probe 47 day 180 and of the record slots of
// both switches): the promotion pairs (upper, lower), the other European leagues by id with a split league right after its
// aggregate twin, the cups, the super cups, reg 7, the CL groups (3), the CL qualifiers (2) with their ties, the EL (5), then the
// leagues, cups and super cups of the other confederations (30, 59, 92), then the regulations that get no fixtures.
// probable: fitted to the one SE log; the game's own step order is not read.
std::vector<int> fill_order(const World& w, const std::vector<int>& regs, bool calendar) {
  auto key = [&](int r) -> std::array<int, 3> {
    const World::RegWords& rw = *reg_of(w, r);
    const int per = period_of(rw);
    if (calendar) {
      // The SetEntrants calls of the 1 January 2022 step (probe 45): South America before Asia, in each the leagues by id (a promotion pair
      // together, the parts of a two-part league right after their aggregate), then the cups, then the super cups. probable (one SE log).
      int id = r, sub = 0;
      for (const Pair& p : kPairs) if (p.lower == r) { id = p.upper; sub = 1; }
      if (rw.w76 >= 0 && reg_of(w, rw.w76)) { id = rw.w76; sub = r; }
      const int cls = rw.type == 1 || rw.type == 5 ? 0 : rw.type == 3 && per == 2 ? 1 : rw.type == 3 && per == 3 ? 2 : 3;
      return {(conf_of(rw) == 5 ? 0 : 10) + cls, id, sub};
    }
    int pair = -1;
    for (size_t i = 0; i < std::size(kPairs); ++i) { if (kPairs[i].upper == r) pair = int(2 * i); if (kPairs[i].lower == r) pair = int(2 * i + 1); }
    if (pair >= 0) return {0, pair, 0};
    const bool eu = conf_of(rw) == 1;
    const int base = eu ? 0 : 9;
    if (rw.type == 1 || rw.type == 6) {
      int id = r, sub = 0;
      if (rw.type == 1 && per == 12)
        for (const auto& [oid, o] : w.reg_words) if (o.type == 6 && o.kind == rw.kind) { id = oid; sub = 1; }
      return {base + 1, id, sub};
    }
    if (rw.type == 3 && per == 2) return {base + 2, r, 0};
    if (rw.type == 3 && per == 3 && r != 7) return {base + 3, r, 0};
    if (r == 7) return {4, 0, 0};
    if (r == 3) return {5, 0, 0};
    if (r == 2) return {6, 0, 0};
    if (r == 5) return {8, 0, 0};
    return {20, r, 0};
  };
  std::vector<int> out = regs;
  std::stable_sort(out.begin(), out.end(), [&](int a, int b) { return key(a) < key(b); });
  return out;
}
}  // namespace season_detail

}  // namespace pes::ml
