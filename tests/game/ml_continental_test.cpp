// CL / EL group stages created by the day driver (reg 3 and 5). From probe 43 dump 25 (start of day 237, the day of the
// last reg 2 return legs) the driver's day step must file what dump 26 holds: entrant lists, the drawn groups' records
// 6740..6979 with dates, rounds and sides. The reg 2 return legs are set to the game's winners first (a free run would
// simulate other winners); the group draw is checked by its constraints, the records by feeding the game's drawn order.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "competition/group_draw.h"
#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

using pes::ml::World;

// Sets every unplayed reg 2 return leg to a result that makes the club in `winners` win the tie.
static void decide_reg2(World& w, const std::set<uint32_t>& winners) {
  for (auto& m : w.matches)
    if (m.reg >= 1024 && (m.reg & 0x3FF) == 2 && m.rules.leg == 1 && !m.played && !m.recorded) {
      const bool home_wins = winners.count(m.home) != 0;
      m.goals = {};
      (home_wins ? m.goals.home : m.goals.away) = 10;
      m.home_goals = m.goals.home;
      m.away_goals = m.goals.away;
      m.played = true;
    }
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto d25 = slurp(std::string(priv) + "/probe43/edit43_25.bin"), d26 = slurp(std::string(priv) + "/probe43/edit43_26.bin");
  if (d25.empty() || d26.empty()) { std::printf("probe 43 dumps 25/26 missing: skipped\n"); return 77; }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());
  const World G = pes::platform::load_ml_world(d26);
  std::set<uint32_t> winners;
  for (uint32_t h : G.reg_teams.at(3)) winners.insert(h);

  auto start = [&] {
    World w = pes::platform::load_ml_world(d25);
    decide_reg2(w, winners);
    return w;
  };
  pes::ml::MlOptions opt;
  opt.sim_user_matches = true;

  // (a) + (b): free draw.
  {
    World w = start();
    CHECK(w.day == 237);
    CHECK(w.reg_teams.at(3).size() == 24 && w.reg_teams.at(5).size() == 40);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    pes::ml::DayReport rep;
    pes::ml::run_day(w, tab, rng, &rep, opt);
    CHECK(rep.group_stages_created == 2);
    for (auto [reg, n] : {std::pair<int, size_t>{3, 32}, {5, 48}}) {
      const auto& got = w.reg_teams.at(reg);
      const auto& want = G.reg_teams.at(reg);
      CHECK(got.size() == n);
      CHECK(std::set<uint32_t>(got.begin(), got.end()) == std::set<uint32_t>(want.begin(), want.end()));
      // pots and associations (same keys as the draw: league key, else country)
      auto assoc = [&](uint32_t h) {
        for (const auto& lk : w.league_keys)
          if (std::find(lk.teams.begin(), lk.teams.end(), h) != lk.teams.end()) return std::pair<int, int>{-1, lk.key};
        return std::pair<int, int>{w.team_of(h)->country, -1};
      };
      auto rank = [&](uint32_t h) {
        const auto it = std::find(w.club_ranking.begin(), w.club_ranking.end(), h);
        return it == w.club_ranking.end() ? size_t(1) << 30 : size_t(it - w.club_ranking.begin());
      };
      std::vector<uint32_t> sorted(want);
      std::stable_sort(sorted.begin(), sorted.end(), [&](uint32_t a, uint32_t b) { return rank(a) < rank(b); });
      if (reg == 3) {  // pot 1 first (priority list), then the rank order
        std::vector<pes::competition::GroupDrawTeam> in;
        for (uint32_t h : sorted) in.push_back({h, uint32_t(rank(h)), -1, -1, w.team_of(h)->country});
        const auto pri = pes::competition::pot1_priority(w.reg_teams.at(7)[0], in, 8, pes::ml::pot1_cup_champions(w));
        std::vector<uint32_t> rest;
        for (uint32_t h : sorted) if (std::find(pri.begin(), pri.end(), h) == pri.end()) rest.push_back(h);
        sorted = pri;
        sorted.insert(sorted.end(), rest.begin(), rest.end());
      }
      const size_t groups = n / 4;
      int bad_assoc = 0, bad_pot = 0, game_bad_assoc = 0;
      for (size_t k = 0; k < groups; ++k) {
        std::set<size_t> pots;
        for (size_t i = 0; i < 4; ++i) {
          const uint32_t h = got[4 * k + i];
          pots.insert(size_t(std::find(sorted.begin(), sorted.end(), h) - sorted.begin()) / groups);
          for (size_t j = i + 1; j < 4; ++j) {
            bad_assoc += assoc(got[4 * k + i]) == assoc(got[4 * k + j]);
            game_bad_assoc += assoc(want[4 * k + i]) == assoc(want[4 * k + j]);
          }
        }
        bad_pot += pots.size() != 4;
      }
      std::printf("reg %d: %zu entrants, same set as the game; groups with a shared association pair: %d (game %d), pot violations %d\n",
                  reg, got.size(), bad_assoc, game_bad_assoc, bad_pot);
      CHECK(bad_assoc <= game_bad_assoc && bad_pot == 0);
    }
  }

  // (c) the game's drawn order: records equal dump 26.
  {
    World w = start();
    pes::competition::Xorshift128 rng;
    rng.s = {1, 2, 3, 4};
    pes::ml::MlOptions o2 = opt;
    o2.forced_group_order[3] = G.reg_teams.at(3);
    o2.forced_group_order[5] = G.reg_teams.at(5);
    pes::ml::run_day(w, tab, rng, nullptr, o2);
    CHECK(w.reg_teams.at(3) == G.reg_teams.at(3) && w.reg_teams.at(5) == G.reg_teams.at(5));
    std::map<uint32_t, const pes::ml::Match*> got, want;
    for (const auto& m : w.matches) if (m.record >= 6740 && m.record < 6980) got[m.record] = &m;
    for (const auto& m : G.matches) if (m.record >= 6740 && m.record < 6980) want[m.record] = &m;
    CHECK(want.size() == 240 && got.size() == 240);
    int bad = 0;
    for (const auto& [rec, g] : got) {
      const auto it = want.find(rec);
      if (it == want.end()) { ++bad; continue; }
      const auto* x = it->second;
      const bool same = g->reg == x->reg && g->round == x->round && g->date == x->date && g->home == x->home && g->away == x->away &&
                        g->rules.leg == x->rules.leg && g->rules.penalties == x->rules.penalties &&
                        g->rules.extra_time == x->rules.extra_time && g->rules.away_goals == x->rules.away_goals;
      if (!same && bad < 5) std::printf("  record %u differs: reg %d/%d round %d/%d date %08x/%08x sides %x %x / %x %x leg %d/%d pen %d/%d et %d/%d ag %d/%d\n", rec, g->reg, x->reg, g->round, x->round, g->date, x->date, g->home, g->away, x->home, x->away, g->rules.leg, x->rules.leg, g->rules.penalties, x->rules.penalties, g->rules.extra_time, x->rules.extra_time, g->rules.away_goals, x->rules.away_goals);
      bad += !same;
    }
    std::printf("group records 6740..6979: %zu made, %zu in the game, %d different\n", got.size(), want.size(), bad);
    CHECK(bad == 0);
    int day_bad = 0, days = 0;
    for (size_t d = 0; d < 365; ++d) {  // day 366 of the loader reads past the game's 365-day table
      auto only_new = [](std::vector<int> v) { v.erase(std::remove_if(v.begin(), v.end(), [](int r) { return r < 6740 || r >= 6980; }), v.end()); return v; };
      const auto a = only_new(w.day_matches[d]), b = only_new(G.day_matches[d]);
      days += !a.empty() || !b.empty();
      if (a != b) std::printf("  day %zu: model %zu entries, game %zu; first %d / %d\n", d, a.size(), b.size(), a.empty() ? -1 : a[0], b.empty() ? -1 : b[0]);
      day_bad += a != b;
    }
    std::printf("day table: %d days hold group records, %d differ in order or content\n", days, day_bad);
    CHECK(days == 12 && day_bad == 0);
  }
  std::printf(fails ? "FAILED\n" : "ml_continental ok\n");
  return fails ? 1 : 0;
}
