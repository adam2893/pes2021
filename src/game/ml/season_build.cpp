#include "ml/season_build.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <set>

#include "competition/derby.h"
#include "competition/fixtures.h"
#include "competition/league_order.h"
#include "ml/continental_next.h"

namespace pes::ml {
namespace {

constexpr uint32_t kInv = pes::competition::kInvalidTeamHandle;
using pes::competition::Xorshift128;

const World::RegWords* reg_of(const World& w, int id) {
  const auto it = w.reg_words.find(id);
  return it == w.reg_words.end() ? nullptr : &it->second;
}
int period_of(const World::RegWords& r) { return int(r.w308 >> 23 & 0x3F); }
int area_of(const World::RegWords& r) { return int(r.w30c >> 7 & 0x3F); }
int conf_of(const World::RegWords& r) { return int(r.w300 >> 25 & 0xF); }

// Removes every record of `reg` from the match table and the day table; returns their indices, ascending.
std::vector<uint32_t> free_records(World& w, int reg) {
  std::vector<uint32_t> old;
  for (const Match& m : w.matches) if (m.reg == reg) old.push_back(m.record);
  if (old.empty()) return old;
  const std::set<uint32_t> gone(old.begin(), old.end());
  for (auto& day : w.day_matches) day.erase(std::remove_if(day.begin(), day.end(), [&](int r) { return gone.count(uint32_t(r)) != 0; }), day.end());
  w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == reg; }), w.matches.end());
  std::sort(old.begin(), old.end());
  return old;
}

// Date list of a regulation (its master id picks the case, its own words the filters), nullopt when the case is not ported.
std::optional<std::vector<pes::competition::RoundDate>> date_list(const World& w, const MlTables& t, int reg) {
  const World::RegWords* rw = reg_of(w, reg);
  const int master = reg & 0x3FF;
  if (!rw || master < 1 || size_t(master) > t.date_case_of.size()) return std::nullopt;
  const auto it = t.date_cases.find(t.date_case_of[size_t(master - 1)]);
  if (it == t.date_cases.end()) return std::nullopt;
  pes::competition::DateRegulation dr;
  dr.mode = rw->w300 >> 29;
  dr.teams = rw->w308 >> 16 & 0x7F;
  dr.period = uint32_t(period_of(*rw));
  return pes::competition::fixture_dates(t.date_case_of[size_t(master - 1)], uint32_t(master), dr, it->second.view());
}

// Days of the season below 180 fall in the next calendar year.
uint32_t season_date(const World& w, int day) {
  return date_from_day_number(day_number(make_date(w.year + (day < 180 ? 1 : 0), 1, 1)) + day);
}

void set_rules(const World& w, Match& m, int leg) {
  const World::RegWords* rw = reg_of(w, m.reg);
  const uint32_t w304 = rw ? rw->w304 : 0;
  m.rules.leg = leg;
  m.rules.penalties = leg != 0 && (w304 >> 3 & 1);
  m.rules.extra_time = leg != 0 && (w304 >> 4 & 1);
  m.rules.away_goals = leg == 1 && (w304 >> 5 & 1);
}

std::vector<uint32_t> table_of(const World& w, int reg) {
  std::vector<uint32_t> v;
  for (const auto& r : reg_table(w, reg)) v.push_back(r.team);
  return v;
}

bool contains(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }

// Promotion pairs: upper league, lower league, clubs moving, promotion playoff regulation (0 = none). The counts are read
// off probe 47 (one switch); the lower league is checked against the upper's +0x7E ("division below") word.
struct Pair { int upper, lower, moving, playoff; };
constexpr Pair kPairs[] = {{17, 79, 3, 83}, {18, 82, 3, 85}, {19, 80, 3, 84}, {20, 81, 2, 0}};

}  // namespace

std::vector<uint32_t> refile_regulation(World& w, const MlTables& t, int reg, const std::vector<uint32_t>& list, Xorshift128& rng,
                                        bool file_draws, size_t* undated) {
  const World::RegWords* rw = reg_of(w, reg);
  w.reg_teams[reg] = list;
  std::vector<Match> fresh;
  if (rw && list.size() >= 2) {
    const auto dates = date_list(w, t, reg);
    auto day_of = [&](uint32_t round, uint32_t kind) {
      if (dates)
        for (const auto& d : *dates) if (uint32_t(d.round) == round && uint32_t(d.flags) == kind) return int(d.day);
      return -1;
    };
    auto handle = [&](uint32_t h) { return h == pes::competition::kBye ? kInv : h; };
    if (rw->type == 1) {
      const auto table = pes::competition::league_round_table(uint32_t(list.size()), rw->w308 >> 29, false);
      for (const auto& lm : pes::competition::league_matches(table, list)) {
        Match m;
        m.reg = reg;
        m.round = int(lm.round);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.date = 0xFFFFFFFFu;
        if (const int d = day_of(lm.round, 2); d >= 0) m.date = season_date(w, d);
        else if (undated) ++*undated;
        set_rules(w, m, 2);
        fresh.push_back(m);
      }
    } else if (rw->type == 3) {
      std::vector<int32_t> none;
      const auto by = t.bye_tables.find(uint32_t(list.size()));
      const auto& bye = by != t.bye_tables.end() ? by->second : none;
      const uint32_t type = uint32_t(rw->type), mode = rw->w300 >> 29, entrants = rw->w308 >> 16 & 0x7F;
      for (const auto& km : pes::competition::knockout_matches(list, bye, [&](uint32_t rc) { return pes::competition::knockout_single_leg(type, mode, entrants, rc); })) {
        Match m;
        m.reg = reg;
        m.round = int(km.round);
        m.home = handle(km.slot14);
        m.away = handle(km.slot18);
        m.date = 0xFFFFFFFFu;
        if (const int d = day_of(km.round, km.kind); d >= 0) m.date = season_date(w, d);
        else if (undated) ++*undated;
        set_rules(w, m, int(km.kind));
        fresh.push_back(m);
      }
    }
  }
  // Slots: the lowest free record indices (the build frees every touched regulation first, then fills them in include-table order;
  // probe 42 shows the new order, probe 47 the old slots because they were already in that order).
  std::set<uint32_t> used;
  for (const Match& m : w.matches) used.insert(m.record);
  uint32_t next = 0;
  std::vector<uint32_t> recs;
  for (Match& m : fresh) {
    while (used.count(next)) ++next;
    m.record = next;
    used.insert(next);
    recs.push_back(next);
  }
  std::sort(recs.begin(), recs.end());
  for (const Match& m : fresh) {
    const int doy = day_of_year(m.date);
    if (has_date(m.date) && doy >= 0 && size_t(doy) < w.day_matches.size()) {
      auto& day = w.day_matches[size_t(doy)];
      day.insert(std::upper_bound(day.begin(), day.end(), int(m.record)), int(m.record));
    }
    w.matches.insert(std::upper_bound(w.matches.begin(), w.matches.end(), m.record, [](uint32_t r, const Match& x) { return r < x.record; }), m);
  }
  if (file_draws)
    for (uint32_t r : recs)
      for (Match& m : w.matches) if (m.record == r) { file_match(w, t, m, rng); break; }
  return recs;
}

std::map<int, std::vector<uint32_t>> season_lists(const World& w, const MlTables& t, Xorshift128& rng) {
  std::map<int, std::vector<uint32_t>> out;
  std::vector<int> regs;
  for (int r : t.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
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
          if (c.type == 1 && c.kind == rw.kind && period_of(c) == per) { for (const auto& row : carried_table(w, id)) l.push_back(row.team); break; }
      // shortcut: the day driver does not file the split's group stage (Competition_Playoff_BuildSplit is not ported), so a free
      // run has no group tables: the league's own table stands for the whole order.
      for (uint32_t h : table_of(w, r)) if (!contains(l, h)) l.push_back(h);
      if (!l.empty()) out[r] = l;
    }
  }
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 6) continue;
    for (const auto& [id, c] : w.reg_words) if (c.type == 1 && c.kind == rw.kind && period_of(c) == 12 && out.count(id)) out[r] = out[id];
  }
  // National cups: the same clubs, a new draw.
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    const auto old = w.reg_teams.find(r);
    if (rw.type == 3 && period_of(rw) == 2 && old != w.reg_teams.end()) {
      auto l = old->second;
      pes::competition::shuffle_teams(l, rng);
      out[r] = l;
    }
  }
  // Super cups: league champion and cup winner of the same area.
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 3 || period_of(rw) != 3) continue;
    int league = -1, cup = -1;
    for (const auto& [id, c] : w.reg_words) {
      if (area_of(c) != area_of(rw) || conf_of(c) != conf_of(rw)) continue;
      if (c.type == 1 && (period_of(c) == 1 || period_of(c) == 12) && (league < 0 || id < league)) league = id;
      if (c.type == 3 && period_of(c) == 2 && (cup < 0 || id < cup)) cup = id;
    }
    if (league < 0 || cup < 0) continue;
    const auto lt = out.count(league) && period_of(*reg_of(w, league)) == 12 ? out[league] : table_of(w, league);
    const uint32_t winner = cup_winner(w, cup);
    if (lt.size() < 2 || winner == kInv) continue;
    // mode 2 (reg 87, Spain): the cup winner is listed first. guess: the one case seen.
    // The champion's own cup win gives the league runner-up as the opponent (regs 86, 88, 89; reg 91 differs, unexplained).
    const uint32_t other = winner == lt[0] ? lt[1] : winner;
    out[r] = rw.w300 >> 29 == 2 ? std::vector<uint32_t>{other, lt[0]} : std::vector<uint32_t>{lt[0], other};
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
    auto fresh_pool = entry_pool(w, 69);  // key 69, best club rank first: the top 3 join the CL groups, the next 3 the qualifiers
    std::vector<uint32_t> l3 = slot_qualifiers(w, t, 3, &twins, taken, false);
    if (el != kInv && !contains(l3, el)) { l3.push_back(el); taken.insert(el); }
    size_t p = 0;
    for (; p < fresh_pool.size() && p < 3; ++p) if (!contains(l3, fresh_pool[p])) { l3.push_back(fresh_pool[p]); taken.insert(fresh_pool[p]); }
    std::vector<uint32_t> l2 = slot_qualifiers(w, t, 2, &twins, taken, false);
    l2.erase(std::remove(l2.begin(), l2.end(), el), l2.end());
    for (; p < fresh_pool.size() && p < 6; ++p) if (!contains(l2, fresh_pool[p])) l2.push_back(fresh_pool[p]);
    pes::competition::shuffle_teams(l2, rng);  // the qualifier draw (DrawByRegulation, logged on probe 47 but not replayed)
    std::vector<uint32_t> l5 = slot_qualifiers(w, t, 5, &twins, taken, true);
    out[3] = l3;
    out[2] = l2;
    out[5] = l5;
  }

  // The user's league is shuffled (Competition_Season_OrderUserLeague).
  if (const Team* u = w.user_team()) {
    pes::competition::LeagueOrderQueries q;
    q.is_cpu = [&](uint32_t h) { const Team* tm = w.team_of(h); return !(tm && tm->user); };
    q.related = [](uint32_t, uint32_t) { return false; };  // shortcut: Derby.bin is not in the World; the rival slot is not placed
    q.rival_eligible = [&](uint32_t a, uint32_t b) { return pes::competition::rival_eligible(t.rivals, a, b); };
    for (auto& [id, l] : out)
      if (reg_of(w, id)->type == 1 && contains(l, u->handle)) pes::competition::order_user_league(l, q, rng);
  }
  return out;
}

// The order the game fills the regulations in (the order of the SetEntrants calls of probe 47 day 180 and of the record slots of
// both switches): the promotion pairs (upper, lower), the other European leagues by id with a split league right after its
// aggregate twin, the cups, the super cups, reg 7, the CL groups (3), the CL qualifiers (2) with their ties, the EL (5), then the
// leagues, cups and super cups of the other confederations (30, 59, 92), then the regulations that get no fixtures.
// probable: fitted to the one SE log; the game's own step order is not read.
std::vector<int> fill_order(const World& w, const std::vector<int>& regs) {
  auto key = [&](int r) -> std::array<int, 3> {
    const World::RegWords& rw = *reg_of(w, r);
    const int per = period_of(rw);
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

SeasonBuildReport run_season_build(World& w, const MlTables& t, Xorshift128& rng) {
  SeasonBuildReport R;
  auto lists = season_lists(w, t, rng);
  std::vector<int> regs;
  for (int r : t.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
  regs = fill_order(w, regs);
  std::map<int, std::vector<int>> kids;
  // ResetRegulation on every touched regulation (and its children) first, then the fills.
  for (int r : regs) {
    for (const auto& [id, c] : w.reg_words) if (id != r && c.w76 == r) kids[r].push_back(id);
    R.records_freed += free_records(w, r).size();
    for (int k : kids[r]) R.records_freed += free_records(w, k).size();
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
    if (rw.type == 1 || rw.type == 3) {
      const auto recs = refile_regulation(w, t, r, list, rng, true, &R.undated);
      R.regs_filed += !recs.empty();
      R.records_filed += recs.size();
    } else {
      w.reg_teams[r] = list;
    }
    if (rw.type == 2) {
      for (int k : kids[r]) {
        const int slot = k >> 10;
        if (r == 2 && slot >= 1 && list.size() >= size_t(2 * slot)) {
          const std::vector<uint32_t> pair{list[size_t(2 * slot - 2)], list[size_t(2 * slot - 1)]};
          const auto recs = refile_regulation(w, t, k, pair, rng, true, &R.undated);
          ++R.regs_filed;
          R.records_filed += recs.size();
        } else release(k);
      }
    }
  }
  return R;
}

}  // namespace pes::ml
