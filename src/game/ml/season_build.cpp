#include "ml/season_build.h"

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

// Days of the season below 180 fall in the next calendar year. calendar_year != 0: a calendar-year regulation, the day counts from 1 January of that year.
// roll_day != 0 (with calendar_year): a day number from roll_day on belongs to the year before calendar_year (the World Cup qualifiers, see wc_qualifiers_build).
uint32_t season_date(const World& w, int day, int calendar_year = 0, int roll_day = 0) {
  if (calendar_year) return date_from_day_number(day_number(make_date(roll_day && day >= roll_day ? calendar_year - 1 : calendar_year, 1, 1)) + day);
  return date_from_day_number(day_number(make_date(w.year + (day < 180 ? 1 : 0), 1, 1)) + day);
}

// A league whose final table feeds the national cup of its area and confederation: a plain or split league, or the aggregate (type 5, period 6)
// of a two-part league (Apertura and Clausura).
bool is_feeder(const World::RegWords& c) { return (c.type == 1 && (int(c.w308 >> 23 & 0x3F) == 1 || int(c.w308 >> 23 & 0x3F) == 12)) || (c.type == 5 && int(c.w308 >> 23 & 0x3F) == 6); }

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
// The last pair is a calendar-year league pair (probe 45, 1 January 2022 build: the bottom 4 of reg 29 go down, the top 4 of reg 163 come up).
constexpr Pair kPairs[] = {{17, 79, 3, 83}, {18, 82, 3, 85}, {19, 80, 3, 84}, {20, 81, 2, 0}, {29, 163, 4, 0}};

// A split league's group table for the next season's list. The second-phase group table carries the first phase's points halved,
// rounded to even (probe 48: 5191 over 2010 needs 23.5 -> 24 and 24.5 -> 24; every other group of 3 leagues follows), plus the
// group's own points; goals are not carried. Equal points: head-to-head points over both phases, then head-to-head goal difference
// (probe 48: 5226 over 1832, 2069 over 1208), then the group's goal difference and goals. probable (one season, 3 groups of ties).
std::vector<uint32_t> split_group(const World& w, int group_reg, int first_phase_reg) {
  using pes::competition::PlayedMatch;
  auto matches_of = [&](int id) {
    std::vector<PlayedMatch> pm;
    for (const Match& m : w.matches)
      if (m.reg == id && (m.played || m.recorded) && m.home != kInv && m.away != kInv) pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
    return pm;
  };
  const auto own_matches = matches_of(group_reg), first_matches = matches_of(first_phase_reg);
  const auto own = pes::competition::league_table(own_matches, pes::competition::TieBreak::GoalDifference);
  const auto first = pes::competition::league_table(first_matches, pes::competition::TieBreak::GoalDifference);
  struct R { uint32_t t; int pts, h2h, h2h_gd, gd, gf; };
  std::vector<R> v;
  for (const auto& r : own) {
    int carried = 0;
    for (const auto& f : first) if (f.team == r.team) carried = int(std::lrint(f.points * 0.5));
    v.push_back({r.team, r.points + carried, 0, 0, r.goals_for - r.goals_against, r.goals_for});
  }
  for (R& a : v)
    for (const auto* ms : {&own_matches, &first_matches})
      for (const PlayedMatch& m : *ms) {
        const bool home = m.home == a.t, away = m.away == a.t;
        if (!home && !away) continue;
        const uint32_t other = home ? m.away : m.home;
        const auto o = std::find_if(v.begin(), v.end(), [&](const R& x) { return x.t == other; });
        if (o == v.end() || o->pts != a.pts) continue;
        const int gf = home ? m.home_goals : m.away_goals, ga = home ? m.away_goals : m.home_goals;
        a.h2h += gf > ga ? 3 : gf == ga ? 1 : 0;
        a.h2h_gd += gf - ga;
      }
  std::stable_sort(v.begin(), v.end(), [](const R& a, const R& b) { return std::make_tuple(-a.pts, -a.h2h, -a.h2h_gd, -a.gd, -a.gf) < std::make_tuple(-b.pts, -b.h2h, -b.h2h_gd, -b.gd, -b.gf); });
  std::vector<uint32_t> out;
  for (const R& r : v) out.push_back(r.t);
  return out;
}

}  // namespace

std::vector<uint32_t> refile_regulation(World& w, const MlTables& t, int reg, const std::vector<uint32_t>& list, Xorshift128& rng,
                                        bool file_draws, size_t* undated, int calendar_year, int roll_day) {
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
      // The second part of a two-part league (period 8) has the first part's pairs with home and away swapped (probe 45, regs 166 / 167 and 168 / 169).
      const auto table = pes::competition::league_round_table(uint32_t(list.size()), rw->w308 >> 29, period_of(*rw) == 8);
      for (const auto& lm : pes::competition::league_matches(table, list)) {
        Match m;
        m.reg = reg;
        m.round = int(lm.round);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.date = 0xFFFFFFFFu;
        if (const int d = day_of(lm.round, 2); d >= 0) m.date = season_date(w, d, calendar_year, roll_day);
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
        if (const int d = day_of(km.round, km.kind); d >= 0) m.date = season_date(w, d, calendar_year, roll_day);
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

std::vector<int> fill_order(const World& w, const std::vector<int>& regs, bool calendar = false);

std::map<uint32_t, int> season_team_keys(const World& w, const MlTables& t) {
  std::map<uint32_t, int> keys;
  for (const Team& tm : w.teams) {
    std::vector<uint8_t> r;
    for (uint32_t idx : tm.roster) {
      if (w.players[idx].w13c >> 26 & 1) continue;  // a player flagged to retire does not count (probe 48: 13 of 13 cup sorts with this, 3 without)
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      r.push_back(uint8_t(pes::team::player_rating(g, t.rating)));
    }
    keys[tm.handle] = pes::team::team_rating(r);
  }
  return keys;
}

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

namespace {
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

std::map<int, std::vector<uint32_t>> lists_for(const World& w, const MlTables& t, const std::vector<int>& regs, bool calendar, Xorshift128& rng,
                                               const std::map<uint32_t, int>* keys, const std::map<int, std::vector<uint32_t>>& given, bool given_final = false,
                                               std::vector<SlotTrace>* trace = nullptr) {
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
  // The aggregate of a two-part league (type 5, period 6: regs 51 and 119, parts 166 / 167 and 168 / 169): the parts' points added (probe 45, 1 January
  // 2022: both lists equal the game's, 20 of 20 places), and both parts take the aggregate's order.
  for (int r : regs) {
    const World::RegWords& rw = *reg_of(w, r);
    if (rw.type != 5 || period_of(rw) != 6) continue;
    std::vector<int> parts;
    for (const auto& [id, c] : w.reg_words) if (c.w76 == r && c.type == 1 && in_set(id)) parts.push_back(id);
    std::vector<pes::competition::PlayedMatch> pm;
    for (const Match& m : w.matches)
      if (std::find(parts.begin(), parts.end(), m.reg) != parts.end() && (m.played || m.recorded) && m.home != kInv && m.away != kInv) pm.push_back({m.home, m.away, m.goals.home, m.goals.away});
    std::vector<uint32_t> l;
    for (const auto& row : pes::competition::league_table(pm, pes::competition::TieBreak::GoalDifference)) l.push_back(row.team);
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
            for (uint32_t h : split_group(w, id, r)) l.push_back(h);
            break;
          }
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

  for (const auto& [id, l] : given) out[id] = l;
  draw_lists(w, t, out, rng, keys, calendar, given_final ? &given : nullptr);
  return out;
}
}  // namespace

std::map<int, std::vector<uint32_t>> season_lists(const World& w, const MlTables& t, Xorshift128& rng, const std::map<uint32_t, int>* keys,
                                                  const std::map<int, std::vector<uint32_t>>& given, std::vector<SlotTrace>* trace) {
  std::vector<int> regs;
  for (int r : t.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
  return lists_for(w, t, regs, false, rng, keys, given, false, trace);
}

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

namespace {
SeasonBuildReport build_regs(World& w, const MlTables& t, std::vector<int> regs, bool calendar, int calendar_year, Xorshift128& rng,
                             const std::map<uint32_t, int>* keys, const std::map<int, std::vector<uint32_t>>& given) {
  SeasonBuildReport R;
  auto lists = lists_for(w, t, regs, calendar, rng, keys, given, calendar);
  regs = fill_order(w, regs, calendar);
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
      const auto recs = refile_regulation(w, t, r, list, rng, true, &R.undated, calendar_year);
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
}  // namespace

SeasonBuildReport run_season_build(World& w, const MlTables& t, Xorshift128& rng, const std::map<uint32_t, int>* keys,
                                   const std::map<int, std::vector<uint32_t>>& given) {
  std::vector<int> regs;
  for (int r : t.switch_regs) if (reg_of(w, r) && std::find(regs.begin(), regs.end(), r) == regs.end()) regs.push_back(r);
  return build_regs(w, t, regs, false, 0, rng, keys, given);
}

SeasonBuildReport run_year_build(World& w, const MlTables& t, int year, Xorshift128& rng, const std::map<uint32_t, int>* keys,
                                 const std::map<int, std::vector<uint32_t>>& given) {
  return build_regs(w, t, calendar_build_regs(w, t), true, year, rng, keys, given);
}

size_t free_include_key(World& w, const MlTables& t, int key) {
  size_t n = 0;
  const auto it = t.include_regs.find(key);
  if (it == t.include_regs.end()) return 0;
  for (int r : it->second) {
    if (!reg_of(w, r)) continue;
    n += free_records(w, r).size();
    w.reg_teams.erase(r);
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
// The entry key of each qualifier regulation (FUN_14150C930 0x14150C930: case 0x24 pushes key 0, 0x25 key 2, 0x26 key 3, 0x27 key 4, 0x28 key 1).
constexpr int kQualEntryKey[5] = {0, 2, 3, 4, 1};
}  // namespace

// FUN_14135E760 -> FUN_141556200 (the entrant picker) -> FUN_1415299b0 (the pot draw), read 2026-11-17; see season_build.h.
std::vector<uint32_t> wc_qualifier_entrants(const World& w, int reg, Xorshift128& rng) {
  std::vector<uint32_t> out;
  const World::RegWords* rw = reg_of(w, reg);
  const auto keys = w.entry_keys.find(reg >= 36 && reg <= 40 ? kQualEntryKey[reg - 36] : -1);
  if (!rw || keys == w.entry_keys.end()) return out;
  const size_t want = rw->w30c & 0x7F;
  // Candidates: the key's team ids as team handles, teams with 11 or more squad players (team +0x424 bits 16-22; the roster length stands in for it).
  std::vector<uint32_t> cand, user;
  for (uint32_t id : keys->second)
    for (const Team& tm : w.teams)
      if (tm.handle >> 14 == id) {
        if (tm.roster.size() >= 11) { cand.push_back(tm.handle); if (tm.user) user.push_back(tm.handle); }
        break;
      }
  // User-controlled sides (+0x41D != 0xFF) go first, shuffled; then the rest by national ranking (the Master League game kind, 9 or 10).
  pes::competition::shuffle_teams(user, rng);
  sort_by_nation_rank(w, cand);
  for (const auto* src : {&user, &cand})
    for (uint32_t h : *src) {
      if (out.size() >= want) break;
      if (!contains(out, h)) out.push_back(h);
    }
  // The pot draw (DrawByRegulation 0x24 to 0x28 -> FUN_1415299B0): +0x307 & 0x3F groups; the list sorted by ranking (+0x230 = 1), cut into pots of
  // that many, each pot shuffled; group g takes the g-th team of every pot; the groups follow each other.
  const size_t groups = rw->w304 >> 24 & 0x3F;
  if (groups == 0 || out.size() % groups != 0) return out;
  sort_by_nation_rank(w, out);
  std::vector<uint32_t> flat;
  for (size_t i = 0; i < out.size(); i += groups) {
    std::vector<uint32_t> pot(out.begin() + std::ptrdiff_t(i), out.begin() + std::ptrdiff_t(i + groups));
    pes::competition::shuffle_teams(pot, rng);
    flat.insert(flat.end(), pot.begin(), pot.end());
  }
  const size_t per = out.size() / groups;
  std::vector<uint32_t> dealt;
  for (size_t g = 0; g < groups; ++g)
    for (size_t r = 0; r < per; ++r) dealt.push_back(flat[r * groups + g]);
  return dealt;
}

WcBuildReport build_wc_qualifiers(World& w, const MlTables& t, int year, Xorshift128& rng, const std::map<int, std::vector<uint32_t>>& given) {
  WcBuildReport R;
  const auto inc = t.include_regs.find(11);
  if (inc == t.include_regs.end()) return R;
  std::vector<int> regs;
  for (int r : inc->second) if (reg_of(w, r)) regs.push_back(r);
  // ResetRegulation on every regulation of the key (FillEntrantLists), then the stored lists: the five masters' picks and their children's equal slices.
  for (int r : regs) { R.records_freed += free_records(w, r).size(); w.reg_teams.erase(r); }
  std::map<int, std::vector<uint32_t>> lists;
  for (int m = 36; m <= 40; ++m) {
    if (std::find(regs.begin(), regs.end(), m) == regs.end()) continue;
    const auto g = given.find(m);
    lists[m] = g != given.end() ? g->second : wc_qualifier_entrants(w, m, rng);
    std::vector<int> kids;
    for (const auto& [id, c] : w.reg_words) if (id != m && c.w76 == m) kids.push_back(id);  // ascending ids, as the game's child order (probe 38: 1063, 2087)
    if (kids.empty() || lists[m].size() % kids.size() != 0) continue;
    const size_t per = lists[m].size() / kids.size();
    for (size_t k = 0; k < kids.size(); ++k)
      lists[kids[k]].assign(lists[m].begin() + std::ptrdiff_t(k * per), lists[m].begin() + std::ptrdiff_t((k + 1) * per));
  }
  // RegisterAll in include-table order: parents keep their list, group children file their league fixtures in the lowest free slots.
  // Dates: the date case's day numbers count from 1 January of year + 1, from the event day (5 August, day 216) on from 1 January of `year`.
  for (int r : regs) {
    const auto it = lists.find(r);
    if (it == lists.end()) continue;
    ++R.lists_set;
    if (reg_of(w, r)->type == 1) {
      const auto recs = refile_regulation(w, t, r, it->second, rng, true, &R.undated, year + 1, 216);
      R.regs_filed += !recs.empty();
      R.records_filed += recs.size();
    } else {
      w.reg_teams[r] = it->second;
    }
  }
  return R;
}

}  // namespace pes::ml
