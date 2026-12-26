// Season free run (guide track C): the day driver from probe 38's last dump (season 1, day 79) to probe 40's day-176
// dump, with the user club's matches simulated too, compared with the game's own end of season. The generator is
// fixed, so results are not expected to equal the game's; the check is that every league finishes and that the
// tables and goal rates look like the game's.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "competition/standings.h"
#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "ml/scene_automation.h"
#include "ml/season_build.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

// Spearman rank correlation of two equally long score lists (average ranks for ties).
static double spearman(const std::vector<double>& a, const std::vector<double>& b) {
  auto ranks = [](const std::vector<double>& v) {
    std::vector<size_t> o(v.size());
    for (size_t i = 0; i < o.size(); ++i) o[i] = i;
    std::sort(o.begin(), o.end(), [&](size_t x, size_t y) { return v[x] < v[y]; });
    std::vector<double> r(v.size());
    for (size_t i = 0; i < o.size();) {
      size_t j = i;
      while (j + 1 < o.size() && v[o[j + 1]] == v[o[i]]) ++j;
      for (size_t k = i; k <= j; ++k) r[o[k]] = (double(i) + double(j)) / 2.0;
      i = j + 1;
    }
    return r;
  };
  const auto ra = ranks(a), rb = ranks(b);
  const double n = double(a.size()), mean = (n - 1) / 2.0;
  double sab = 0, saa = 0, sbb = 0;
  for (size_t i = 0; i < a.size(); ++i) {
    sab += (ra[i] - mean) * (rb[i] - mean);
    saa += (ra[i] - mean) * (ra[i] - mean);
    sbb += (rb[i] - mean) * (rb[i] - mean);
  }
  return saa > 0 && sbb > 0 ? sab / std::sqrt(saa * sbb) : 1.0;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto start = slurp(std::string(priv) + "/probe38/edit38_5.bin");
  const auto end = slurp(std::string(priv) + "/probe40/edit40_15.bin");
  if (start.empty() || end.empty()) { std::printf("probe 38/40 dumps missing: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  CHECK(tab.complete());

  pes::ml::World w = pes::platform::load_ml_world(start);
  const pes::ml::World G = pes::platform::load_ml_world(end);
  const int64_t stop = pes::ml::day_number(G.date);
  std::printf("free run from day %d to day %d\n", w.day, G.day);
  std::map<uint32_t, bool> unplayed_at_start;  // records the free run has to play
  for (const auto& m : w.matches) unplayed_at_start[m.record] = !m.recorded;

  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  pes::ml::MlOptions opt;
  opt.scene_answer = pes::ml::first_answer();
  opt.sim_user_matches = true;
  int steps = 0;
  size_t played = 0, playoffs = 0;
  while (pes::ml::day_number(w.date) < stop && steps < 400) {
    pes::ml::DayReport r;
    pes::ml::run_day(w, tab, rng, &r, opt);
    played += r.matches_played;
    playoffs += r.playoffs_created;
    ++steps;
  }
  std::printf("%d day steps, %zu matches played, playoffs created %zu\n", steps, played, playoffs);
  CHECK(pes::ml::day_number(w.date) == stop);
  CHECK(playoffs == 3);  // the two promotion playoffs (England, Spain) and the Chilean reg 160 (filed after reg 168 ends on 2 May; the game's dump holds its records too)

  // League regulations: league records (+4 tag 2) finished in the game's dump.
  std::map<int, std::vector<const pes::ml::Match*>> game_leagues;
  for (const auto& m : G.matches)
    if (m.rules.leg == 2 && m.recorded && m.home != pes::competition::kInvalidTeamHandle) game_leagues[m.reg].push_back(&m);
  int leagues = 0, finished = 0, same_champion = 0;
  double rho_sum = 0, rho_min = 1;
  long model_goals = 0, model_n = 0, game_goals = 0, game_n = 0;
  for (const auto& [reg, gms] : game_leagues) {
    size_t all = 0, done = 0;
    for (const auto& m : w.matches)
      if (m.reg == reg && m.rules.leg == 2 && m.home != pes::competition::kInvalidTeamHandle) {
        ++all;
        done += m.played || m.recorded;
        if (m.played && unplayed_at_start[m.record]) { model_goals += m.goals.home + m.goals.away; ++model_n; }
      }
    for (const auto* m : gms)
      if (unplayed_at_start[m->record]) { game_goals += m->goals.home + m->goals.away; ++game_n; }
    if (all != gms.size() || all < 30) continue;  // cups and odd regulations with tag-2 legs are not leagues
    ++leagues;
    finished += done == all;
    const auto mt = pes::ml::reg_table(w, reg), gt = pes::ml::reg_table(G, reg);
    std::map<uint32_t, double> gp;
    for (const auto& row : gt) gp[row.team] = row.points;
    std::vector<double> a, b;
    for (const auto& row : mt) { a.push_back(row.points); b.push_back(gp[row.team]); }
    const double rho = spearman(a, b);
    rho_sum += rho;
    rho_min = std::min(rho_min, rho);
    same_champion += !mt.empty() && !gt.empty() && mt.front().team == gt.front().team;
    std::printf("  reg %3d: %zu matches, %s; rank correlation of points with the game %.2f; champion %s\n", reg, all,
                done == all ? "finished" : "NOT FINISHED", rho, mt.front().team == gt.front().team ? "same" : "different");
  }
  const double mg = model_n ? double(model_goals) / double(model_n) : 0, gg = game_n ? double(game_goals) / double(game_n) : 0;
  std::printf("leagues %d, finished %d, same champion %d; mean rank correlation %.2f (min %.2f); goals per league "
              "match after day %d: model %.2f (%ld), game %.2f (%ld)\n",
              leagues, finished, same_champion, leagues ? rho_sum / leagues : 0, rho_min, 79, mg, model_n, gg, game_n);
  CHECK(leagues >= 20 && finished == leagues);
  CHECK(leagues && rho_sum / leagues >= 0.6);
  CHECK(gg > 0 && std::fabs(mg - gg) / gg <= 0.25);
  // Season 2 in full, from probe 44's first dump (day 213, preseason) to 28 June: every match record the world holds
  // must be played. The CL / EL groups (children (k << 10) | reg) and knockouts (regs 4, 6) are created by the driver.
  {
    const auto s2 = slurp(std::string(priv) + "/probe44/edit44_1.bin");
    if (s2.empty()) std::printf("probe 44 dump missing: season 2 part skipped\n");
    else {
      pes::ml::World v = pes::platform::load_ml_world(s2);
      pes::competition::Xorshift128 r2;
      r2.s = {123456789u, 362436069u, 521288629u, 88675123u};
      const int64_t stop2 = pes::ml::day_number(pes::ml::make_date(v.year + 1, 6, 28));
      int steps2 = 0;
      size_t played2 = 0, fills = 0, po2 = 0, groups2 = 0, kos2 = 0, draws2 = 0, lists2 = 0, builds2 = 0, cwc2 = 0;
      // The game frees the Libertadores and AFC knockouts of the ending year on 1 January (the calendar-year regulations' records
      // go: FINDINGS 2026-11-09), so their completion is read in the last step of 2021.
      size_t lib_n = 0, lib_done = 0, afc_n = 0, afc_done = 0;
      uint32_t lib_winner = pes::competition::kInvalidTeamHandle, afc_winner = lib_winner;
      while (pes::ml::day_number(v.date) < stop2 && steps2 < 500) {
        if ((v.date & 0xFFFF) == 2021) {
          lib_n = lib_done = afc_n = afc_done = 0;
          for (const auto& m : v.matches) {
            if (m.reg == 10) { ++lib_n; lib_done += m.played || m.recorded; }
            if (m.reg == 16) { ++afc_n; afc_done += m.played || m.recorded; }
          }
          lib_winner = pes::ml::cup_winner(v, 10);
          afc_winner = pes::ml::cup_winner(v, 16);
        }
        pes::ml::DayReport r;
        pes::ml::run_day(v, tab, r2, &r, opt);
        played2 += r.matches_played;
        fills += r.bracket_fills;
        draws2 += r.ko_draws;
        po2 += r.playoffs_created;
        groups2 += r.group_stages_created;
        kos2 += r.knockouts_created;
        lists2 += r.next_lists_built;
        builds2 += r.continental_builds;
        cwc2 += r.cwc_created;
        ++steps2;
      }
      size_t open = 0, group_records = 0, group_played = 0, ko_records = 0, ko_played = 0;
      for (const auto& m : v.matches)
        if ((m.reg == 4 || m.reg == 6)) { ++ko_records; ko_played += m.played; }
      // Libertadores and AFC knockouts (regs 10, 16) are carried over from season 1 (8 and 16 records already played);
      // their later rounds are filled by the round draws and the bracket and must all be played by the end of 2021 (counted above).
      std::printf("season 2: round draws %zu (regs 4, 6, 10, 16)\n", draws2);
      std::printf("season 2: Libertadores knockout %zu of %zu records played (winner %x), AFC knockout %zu of %zu (winner %x)\n",
                  lib_done, lib_n, lib_winner, afc_done, afc_n, afc_winner);
      CHECK(lib_n == 29 && lib_done == lib_n && afc_n == 30 && afc_done == afc_n);
      CHECK(lib_winner != pes::competition::kInvalidTeamHandle && afc_winner != pes::competition::kInvalidTeamHandle);
      std::map<int, int> open_by_reg;
      for (const auto& m : v.matches)
        if (m.reg >= 1024 && ((m.reg & 0x3FF) == 3 || (m.reg & 0x3FF) == 5)) { ++group_records; group_played += m.played; }
      size_t friendly_open = 0;  // the user club's yearly friendly (reg 103): filed on 6 March, played on 29 June (captures: still open in 37 of March to June 2022, played in 15 of June and July)
      size_t icc_open = 0;  // the next International Champions Cup (regs 105 / 107, filed on day 175, dated August) is still ahead
      for (const auto& m : v.matches) {
        if (!m.played && !m.recorded && (m.reg == 105 || m.reg == 107) && pes::ml::day_number(m.date) > stop2) { ++icc_open; continue; }
        if (!m.played && !m.recorded && m.reg == 103 && m.date == pes::ml::make_date(v.year, 6, 29)) { ++friendly_open; continue; }
        // The 2022 Libertadores and AFC knockouts (regs 10, 16) are created once the 2021 records are freed on 1 January; their later rounds are dated after 28 June.
        if (!m.played && !m.recorded && (m.reg == 10 || m.reg == 16) && pes::ml::day_number(m.date) > stop2) continue;
        // The calendar-year cups and super cups filed on 1 January 2022 (ml_year_build) run to the end of the year: their last rounds are dated after 28 June.
        if (!m.played && !m.recorded && pes::ml::day_number(m.date) > stop2 &&
            std::find(tab.competitions.year_turn_regs.begin(), tab.competitions.year_turn_regs.end(), m.reg & 0x3FF) != tab.competitions.year_turn_regs.end()) continue;
        if (!m.played && !m.recorded && m.reg >= 1024 && (m.reg & 0x3FF) == 34 && pes::ml::day_number(m.date) > stop2) continue;  // the 2022 World Cup groups, filed on 5 August 2021, dated July 2022
        if (!m.played && !m.recorded) { ++open; ++open_by_reg[m.reg]; }
      }
      std::printf("season 2: %d day steps, %zu matches, %zu bracket fills, %zu playoffs; %zu records unplayed; group stages created %zu, "
                  "group records %zu (%zu played); knockout stages created %zu, records %zu (%zu played), CL winner %x, EL winner %x\n",
                  steps2, played2, fills, po2, open, groups2, group_records, group_played, kos2, ko_records, ko_played,
                  pes::ml::cup_winner(v, 4), pes::ml::cup_winner(v, 6));
      for (const auto& [reg, n] : open_by_reg) std::printf("  reg %d: %d unplayed\n", reg, n);
      // Next season's Libertadores (regs 8, 9) and AFC (reg 15) and this season's Club World Cup (reg 1), created by the driver on
      // 28 November (reg 1), 5 and 12 December (lists), 31 December (reg 8 ties, reg 15 groups) and in February (reg 9 groups).
      size_t c1 = 0, c8 = 0, c9 = 0, c15 = 0, played_new = 0;
      for (const auto& m : v.matches) {
        const int base = m.reg >= 1024 ? m.reg & 0x3FF : -1;
        c1 += m.reg == 1;
        c8 += base == 8;
        c9 += base == 9;
        c15 += base == 15;
        if (m.reg == 1 || base == 8 || base == 9 || base == 15) played_new += m.played;
      }
      std::printf("season 2: next-season lists %zu, builds %zu, Club World Cup %zu; records reg 1 %zu, reg 8 ties %zu, reg 9 groups %zu, reg 15 groups %zu "
                  "(%zu played); live lists reg 8 %zu, reg 9 %zu, reg 15 %zu\n",
                  lists2, builds2, cwc2, c1, c8, c9, c15, played_new, v.reg_teams[8].size(), v.reg_teams[9].size(), v.reg_teams[15].size());
      CHECK(lists2 == 2 && builds2 == 2 && cwc2 == 1);
      CHECK(c1 == 4 && c8 == 8 && c9 == 96 && c15 == 96 && played_new == 204);
      CHECK(v.reg_teams[8].size() == 8 && v.reg_teams[9].size() == 32 && v.reg_teams[15].size() == 32);
      CHECK(open == 0 && po2 == 4 && fills > 20 && icc_open == 12 && friendly_open == 1);  // two promotion playoffs, Chile's reg 161 (November) and reg 160 (May)
      CHECK(groups2 == 2 && group_records == 240 && group_played == 240);
      CHECK(kos2 == 4 && ko_records == 29 + 61 && ko_played == ko_records);  // CL, EL and the new Libertadores and AFC knockouts
      CHECK(pes::ml::cup_winner(v, 4) != pes::competition::kInvalidTeamHandle && pes::ml::cup_winner(v, 6) != pes::competition::kInvalidTeamHandle);

      // Across 1 July 2022 into season 3: run_day to the switch date, then the season switch (players) and the new-season build
      // (lists and fixtures of the regulations of the day-181 events), then a free run through the first weeks of the new season.
      CHECK(v.year == 2022);  // the year turn of 1 January 2022 moved the world's year
      const int64_t july1 = pes::ml::day_number(pes::ml::make_date(2022, 7, 1));
      pes::ml::MlOptions to_july = opt;  // the model has no 2022 calendar events (the day table holds the dump's year): the stop date is the caller's
      to_july.stop_date = pes::ml::make_date(2022, 7, 1);
      {
        pes::ml::DayReport r;
        while (pes::ml::day_number(v.date) < july1 && steps2 < 600) { pes::ml::run_day(v, tab, r2, &r, to_july); ++steps2; }
      }
      std::printf("date before the switch: %08x (day %d)\n", v.date, v.day);
      CHECK(v.date == pes::ml::make_date(2022, 7, 1));
      const size_t records_before = v.matches.size();
      if (std::getenv("PES_BUILDDBG")) {
        pes::competition::Xorshift128 rr = r2;
        const auto ls = pes::ml::season_lists(v, tab, rr);
        for (int r : tab.competitions.switch_regs) {
          const auto rw = v.reg_words.find(r);
          if (rw == v.reg_words.end() || ls.count(r)) continue;
          size_t n = 0;
          for (const auto& m : v.matches) n += m.reg == r;
          if (n) std::printf("  no list for reg %d (type %d kind %d): %zu records\n", r, rw->second.type, rw->second.kind, n);
        }
      }
      auto sw = pes::ml::run_season_switch_pre(v, tab, r2);  // the game's order (C2): the build between the two parts of the switch
      const auto keys = pes::ml::season_team_keys(v, tab.development);   // the cup sort sees the squads after the step's moves, before the development
      const auto br = pes::ml::run_season_build(v, tab, r2, &keys);
      pes::ml::run_season_switch_post(v, tab, r2, sw);
      std::printf("switch 1 July 2022: retired %zu, renewed %zu; build: %zu regulations touched, %zu lists, %zu regulations filed, %zu records filed "
                  "(records %zu -> %zu), %zu undated\n", sw.retired, sw.renewed, br.touched, br.lists_set, br.regs_filed, br.records_filed, records_before,
                  v.matches.size(), br.undated);
      CHECK(br.touched >= 90 && br.regs_filed >= 50 && br.records_filed > 6000 && br.undated == 0);
      std::printf("lists after the build: reg 17 %zu, reg 79 %zu, reg 2 %zu, reg 3 %zu, reg 5 %zu\n", v.reg_teams[17].size(), v.reg_teams[79].size(), v.reg_teams[2].size(), v.reg_teams[3].size(), v.reg_teams[5].size());
      CHECK(v.reg_teams.at(17).size() == 20 && v.reg_teams.at(79).size() == 24 &&
            v.reg_teams.at(3).size() >= 22 && v.reg_teams.at(3).size() <= 24);  // a club that wins the league and the cup takes one slot, not two; reg 2's size (16 in the game) depends on the generator path and is checked in audit_five_seasons
      size_t fresh_dated = 0, first_day = SIZE_MAX;
      const int64_t sep30 = pes::ml::day_number(pes::ml::make_date(2022, 9, 30));
      size_t open_before = 0;
      for (const auto& m : v.matches)
        if (!m.played && !m.recorded && pes::ml::has_date(m.date) && pes::ml::day_number(m.date) > july1) {
          ++open_before;
          if (pes::ml::day_number(m.date) < sep30) ++fresh_dated;
          first_day = std::min<size_t>(first_day, size_t(pes::ml::day_number(m.date) - july1));
        }
      size_t played3 = 0, steps3 = 0;
      const int64_t stop3 = pes::ml::day_number(pes::ml::make_date(2022, 9, 30));
      while (pes::ml::day_number(v.date) < stop3 && steps3 < 200) {
        pes::ml::DayReport r;
        pes::ml::run_day(v, tab, r2, &r, opt);
        played3 += r.matches_played;
        ++steps3;
      }
      size_t late = 0;  // fixtures dated before the stop day (30 September) that are still unplayed
      for (const auto& m : v.matches)
        if (!m.played && !m.recorded && pes::ml::has_date(m.date) && pes::ml::day_number(m.date) < stop3 && pes::ml::day_number(m.date) >= july1) {
          ++late;
          std::printf("  still unplayed: reg %d round 0x%X date %08x sides %x / %x\n", m.reg, m.round, m.date, m.home, m.away);
        }
      // The World Cup (reg 35): the third-place match takes the two semi-final losers (probe 49) and is played with the final on 23 July 2022.
      {
        size_t third = 0, third_played = 0;
        for (const auto& m : v.matches) if (m.reg == 35 && m.round == 0x36) { ++third; third_played += m.played; }
        std::printf("World Cup third-place matches %zu, played %zu\n", third, third_played);
        CHECK(third == 1 && third_played == 1);
      }
      std::printf("season 3: %zu unplayed dated records after the build (%zu due by 30 September, first %zu days after 1 July); %zu day steps to 30 September, %zu matches played, %zu still unplayed\n",
                  open_before, fresh_dated, first_day, steps3, played3, late);
      CHECK(open_before > 6000 && fresh_dated > 200 && played3 >= fresh_dated - 20 && late <= 20);
    }
  }
  std::printf(fails ? "FAILED\n" : "ml_season ok\n");
  return fails ? 1 : 0;
}
