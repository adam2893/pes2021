// Season builds, part 1 (split from season_build.cpp 2026-11-22, no behaviour change): the shared helpers and refile_regulation.
#include "ml/ml_day_internal.h"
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
#include "ml/standings_world.h"
#include "team/rating.h"

namespace pes::ml {
namespace season_detail {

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
std::optional<std::vector<pes::competition::RoundDate>> date_list(const World& w, const CompetitionTables& t, int reg) {
  const World::RegWords* rw = reg_of(w, reg);
  const int master = reg & 0x3FF;
  const auto format = t.formats.find(master);
  if (!rw || format == t.formats.end() || format->second.lists.empty()) return std::nullopt;
  pes::competition::DateRegulation dr;
  dr.mode = rw->date_mode();
  dr.teams = rw->live_teams();
  dr.period = uint32_t(period_of(*rw));
  dr.legs = rw->legs();
  return pes::competition::fixture_dates(uint32_t(format->second.date_case), uint32_t(master), dr, format->second.date_data());
}

// Days of the season below 180 fall in the next calendar year. calendar_year != 0: a calendar-year regulation, the day counts from 1 January of that year.
// roll_day != 0 (with calendar_year): a day number from roll_day on belongs to the year before calendar_year (the World Cup qualifiers, see wc_qualifiers_build).
uint32_t season_date(const World& w, int day, int calendar_year, int roll_day) {
  if (calendar_year) return date_from_day_number(day_number(make_date(roll_day && day >= roll_day ? calendar_year - 1 : calendar_year, 1, 1)) + day);
  return date_from_day_number(day_number(make_date(w.year + (day < 180 ? 1 : 0), 1, 1)) + day);
}

// A league whose final table feeds the national cup of its area and confederation: a plain or split league, or the aggregate (type 5, period 6)
// of a two-part league (Apertura and Clausura).
bool is_feeder(const World::RegWords& c) { return (c.type == 1 && (int(c.period()) == 1 || int(c.period()) == 12)) || (c.type == 5 && int(c.period()) == 6); }

std::vector<uint32_t> table_of(const World& w, int reg) {
  std::vector<uint32_t> v;
  for (const auto& r : reg_table(w, reg)) v.push_back(r.team);
  return v;
}

bool contains(const std::vector<uint32_t>& v, uint32_t x) { return std::find(v.begin(), v.end(), x) != v.end(); }
}  // namespace season_detail

using namespace season_detail;

std::vector<uint32_t> refile_regulation(World& w, const CompetitionTables& t, int reg, const std::vector<uint32_t>& list, Xorshift128& rng,
                                        bool file_draws, size_t* undated, int calendar_year, int roll_day) {
  const World::RegWords* rw = reg_of(w, reg);
  w.reg_teams[reg] = list;
  // BuildFixturesAndEnter's builders succeed whenever the regulation exists (season_creation.cpp), then OnCompetitionEntered gives the
  // live list its competition slots; the slots do not depend on the fixtures, so they are taken here.
  enter_competition(w, reg, list);
  // The number of entrants, which decides the dates of some leagues. In a career every regulation has it from its creation on; in the mode League the parts
  // of a two-part league have no clubs before their first year (0x14126FF30 gives them none).
  if (const auto it = w.reg_words.find(reg); w.mode.kind == World::Mode::Kind::league && it != w.reg_words.end() && it->second.live_teams() == 0)
    it->second.w308 = (it->second.w308 & ~(0x7Fu << 16)) | uint32_t(list.size() & 0x7F) << 16;
  std::vector<Match> fresh;
  if (rw && list.size() >= 2) {
    const auto dates = date_list(w, t, reg);
    auto day_of = [&](uint32_t round, uint32_t kind) {
      if (dates)
        for (const auto& d : *dates) if (uint32_t(d.round) == round && uint32_t(d.flags) == kind) return int(d.day);
      return -1;
    };
    auto handle = [&](uint32_t h) { return h == pes::competition::kBye ? kInv : h; };
    if (rw->type == 4) {  // Competition_FixtureBuilder_BuildKind4 (0x1413F63E0): the first team against each of the others
      for (size_t k = 1; k < list.size(); ++k) {
        Match m;
        m.reg = reg;
        m.round = int(k) - 1;
        m.home = list[0];
        m.away = list[k];
        m.date = 0xFFFFFFFFu;
        if (const int d = day_of(uint32_t(m.round), 2); d >= 0) m.date = season_date(w, d, calendar_year, roll_day);
        else if (undated) ++*undated;
        detail::set_rules(w, m, 2);
        fresh.push_back(m);
      }
    } else if (rw->type == 1) {
      // The second part of a two-part league (period 8) has the first part's pairs with home and away swapped (probe 45, regs 166 / 167 and 168 / 169).
      const auto table = pes::competition::league_round_table(uint32_t(list.size()), rw->legs(), period_of(*rw) == 8);
      // The fixed group tables of BuildLeague where they apply (competition::group_builder_matches; the AFC groups: probe 38's 16
      // groups and the 8 of the creation build of probes 62e to 62l equal its table record for record).
      const auto special = pes::competition::group_builder_matches(uint32_t(reg), rw->legs(), list);
      for (const auto& lm : special ? *special : pes::competition::league_matches(table, list)) {
        Match m;
        m.reg = reg;
        m.round = int(lm.round);
        m.home = lm.slot14;
        m.away = lm.slot18;
        m.date = 0xFFFFFFFFu;
        if (const int d = day_of(lm.round, 2); d >= 0) m.date = season_date(w, d, calendar_year, roll_day);
        else if (undated) ++*undated;
        detail::set_rules(w, m, 2);
        fresh.push_back(m);
      }
    } else if (rw->type == 3) {
      std::vector<int32_t> none;
      const auto by = t.bye_tables.find(uint32_t(list.size()));
      const auto& bye = by != t.bye_tables.end() ? by->second : none;
      const uint32_t type = uint32_t(rw->type), mode = rw->date_mode(), entrants = rw->live_teams();
      auto ties = pes::competition::knockout_matches(list, bye, [&](uint32_t rc) { return pes::competition::knockout_single_leg(type, mode, entrants, rc); });
      if (rw->third_place_match()) ties.push_back({0x36, 2, pes::competition::kBye, pes::competition::kBye, 0});  // the third-place match (reg 46: probe 114)
      for (const auto& km : ties) {
        Match m;
        m.reg = reg;
        m.round = int(km.round);
        m.home = handle(km.slot14);
        m.away = handle(km.slot18);
        m.date = 0xFFFFFFFFu;
        if (const int d = day_of(km.round, km.kind); d >= 0) m.date = season_date(w, d, calendar_year, roll_day);
        else if (undated) ++*undated;
        detail::set_rules(w, m, int(km.kind));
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
    w.matches.insert(std::upper_bound(w.matches.begin(), w.matches.end(), m.record, [](uint32_t r, const Match& x) { return r < x.record; }), m);
    detail::file_on_day(w, m);
  }
  if (file_draws)
    for (uint32_t r : recs)
      for (Match& m : w.matches) if (m.record == r) { file_match(w, t, m, rng); break; }
  return recs;
}

}  // namespace pes::ml
