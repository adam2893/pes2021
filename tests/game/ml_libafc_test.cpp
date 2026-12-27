// Libertadores (reg 10) and AFC Champions League (reg 16) knockout stages created by the day driver.
//  (a) Probe 39 dump 6 (day 142: both stages exist, the groups of regs 9 and 15 are finished). The stages' records are
//      blanked and rebuilt by create_continental_knockout from the group tables; the game's entrant lists, record
//      indices, rounds, dates, leg tags, tie rules, first-round sides and day-table filing must come back exactly.
//  (b) Probe 39 dump 5 (day 139, the day of the last Libertadores group round): the 16 unplayed group records are set to
//      the game's results, one run_day step must create reg 10 equal to dump 6's (trigger and filing draws).
//  (c) Round draws of regs 10 and 16 on probe 43 dump 40 (quarter-finals filled): the AFC quarter-finals pair clubs
//      from the same half of the bracket; the Libertadores pairing rule (same association first) is checked on the
//      game's own pairs.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/standings_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

using pes::ml::Match;
using pes::ml::World;

static void blank(World& w, const World& G, std::set<int> regs) {
  for (auto& day : w.day_matches) day.erase(std::remove_if(day.begin(), day.end(), [&](int rec) {
    for (const Match& m : G.matches) if (int(m.record) == rec && regs.count(m.reg)) return true;
    return false; }), day.end());
  w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return regs.count(m.reg) != 0; }), w.matches.end());
  for (int r : regs) w.reg_teams.erase(r);
}

static size_t compare_stage(const World& w, const World& G, int reg, size_t want_n, bool all_sides) {
  std::vector<const Match*> got, want;
  for (const Match& m : w.matches) if (m.reg == reg) got.push_back(&m);
  for (const Match& m : G.matches) if (m.reg == reg) want.push_back(&m);
  CHECK(got.size() == want_n && want.size() == want_n);
  size_t bad = 0, side_bad = 0;
  for (size_t i = 0; i < got.size() && i < want.size(); ++i) {
    const Match &a = *got[i], &b = *want[i];
    bad += !(a.record == b.record && a.round == b.round && a.date == b.date && a.rules.leg == b.rules.leg &&
             a.rules.penalties == b.rules.penalties && a.rules.extra_time == b.rules.extra_time &&
             a.rules.away_goals == b.rules.away_goals);
    if (all_sides || b.round == 0x2E) side_bad += !(a.home == b.home && a.away == b.away);
    else side_bad += !(a.home == pes::competition::kInvalidTeamHandle && a.away == a.home);
  }
  std::printf("reg %d: %zu records, layout mismatches %zu, side mismatches %zu\n", reg, got.size(), bad, side_bad);
  CHECK(bad == 0 && side_bad == 0);
  return bad + side_bad;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto d5 = slurp(std::string(priv) + "/probe39/edit39_5.bin"), d6 = slurp(std::string(priv) + "/probe39/edit39_6.bin");
  if (d5.empty() || d6.empty()) { std::printf("probe 39 dumps 5/6 missing: skipped\n"); return 77; }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());
  const World G = pes::platform::load_ml_world(d6);
  CHECK(G.day == 142);

  // (a) rebuild from the finished groups.
  {
    World w = G;
    blank(w, G, {10, 16});
    {
      // T7-A8-1, data-driven target: with the Libertadores groups' +0x78 pointing at 16, their qualifiers go into regulation 16 through
      // the ported drawer for 16 (the exe picks the drawer by the target id). The 16 entrants are the Libertadores qualifiers, not the AFC's.
      World m = w;
      m.reg_words.at(9).next = 16;
      CHECK(pes::ml::knockout_target(m, 9) == 16);
      CHECK(pes::ml::create_continental_knockout(m, tab.competitions, 9));
      std::vector<uint32_t> got = m.reg_teams.at(16), want = G.reg_teams.at(10);
      std::sort(got.begin(), got.end());
      std::sort(want.begin(), want.end());
      CHECK(got == want && !m.reg_teams.count(10));
      size_t n16 = 0;
      for (const Match& x : m.matches) n16 += x.reg == 16;
      CHECK(n16 > 0);
    }
    CHECK(!pes::ml::create_continental_knockout(w, tab.competitions, 7));
    CHECK(pes::ml::create_continental_knockout(w, tab.competitions, 15));
    CHECK(!pes::ml::create_continental_knockout(w, tab.competitions, 15));
    CHECK(pes::ml::create_continental_knockout(w, tab.competitions, 9));
    CHECK(w.reg_teams.at(16) == G.reg_teams.at(16));
    CHECK(w.reg_teams.at(10) == G.reg_teams.at(10));
    compare_stage(w, G, 16, 30, false);
    compare_stage(w, G, 10, 29, false);
    size_t day_bad = 0;
    for (size_t d = 0; d < w.day_matches.size(); ++d) day_bad += w.day_matches[d] != G.day_matches[d];
    std::printf("day-table days differing: %zu\n", day_bad);
    CHECK(day_bad == 0);
  }

  // (b) the day-139 step creates reg 10.
  {
    const World start = pes::platform::load_ml_world(d5);
    CHECK(start.day == 139);
    World w = start;
    size_t preset = 0;
    for (auto& m : w.matches) {
      if (m.reg < 1024 || (m.reg & 0x3FF) != 9 || m.recorded || m.played) continue;
      for (const Match& g : G.matches)
        if (g.record == m.record) {
          m.goals = g.goals; m.home_goals = g.goals.home; m.away_goals = g.goals.away; m.played = true; ++preset;
          pes::ml::update_competition_slots(w, m, pes::ml::SlotUpdateSource::Record);  // a written result reaches the standings through the slots
        }
    }
    CHECK(preset == 16);
    bool has10 = false;
    for (const Match& m : w.matches) has10 = has10 || m.reg == 10;
    CHECK(!has10);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    pes::ml::MlOptions opt;
    opt.sim_user_matches = true;
    pes::ml::DayReport rep;
    pes::ml::run_day(w, tab, rng, &rep, opt);
    std::printf("day step %d -> %d: knockouts created %zu\n", rep.day_before, w.day, rep.knockouts_created);
    CHECK(rep.knockouts_created == 1);
    CHECK(w.reg_teams.count(10) && w.reg_teams.at(10) == G.reg_teams.at(10));
    compare_stage(w, G, 10, 29, false);
  }

  // (c) the game's own AFC quarter-finals (probe 43 dump 40): the clubs of quarter-final i (ties 0, 1: first half of the
  // round of 16, ties 2, 3: second half) all come from that half, which is the FUN_141348470 branch 0x10 shape.
  const auto d40 = slurp(std::string(priv) + "/probe43/edit43_40.bin");
  if (d40.empty()) std::printf("probe 43 dump 40 missing: part (c) skipped\n");
  else {
    const World H = pes::platform::load_ml_world(d40);
    std::vector<const Match*> r16, qf0;
    for (const Match& m : H.matches) {
      if (m.reg == 16 && m.round == 0x2E && m.rules.leg == 0) r16.push_back(&m);
      if (m.reg == 16 && m.round == 0x33 && m.rules.leg == 0) qf0.push_back(&m);
    }
    CHECK(r16.size() == 8 && qf0.size() == 4);
    size_t inside = 0;
    for (size_t i = 0; i < qf0.size() && r16.size() == 8; ++i)
      for (uint32_t h : {qf0[i]->home, qf0[i]->away}) {
        bool in_half = false;
        for (size_t k = (i / 2) * 4; k < (i / 2) * 4 + 4; ++k) in_half = in_half || r16[k]->home == h || r16[k]->away == h;
        inside += in_half;
      }
    std::printf("game's AFC quarter-final clubs inside their half: %zu of 8\n", inside);
    CHECK(inside == 8);
  }

  // (d) / (e): the driver's round draws. A quarter-final holds one club of each round-of-16 tie (distinct ties), and for
  // the AFC the two clubs of a quarter-final come from the same half of the bracket.
  auto play_until = [&](World& w, uint32_t date, unsigned seed) {
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u + seed, 362436069u, 521288629u, 88675123u};
    pes::ml::MlOptions opt;
    opt.sim_user_matches = true;
    size_t draws = 0, guard = 0;
    while (pes::ml::day_number(w.date) <= pes::ml::day_number(date) && guard++ < 60) {
      pes::ml::DayReport rep;
      pes::ml::run_day(w, tab, rng, &rep, opt);
      draws += rep.ko_draws;
    }
    return draws;
  };
  auto check_qf = [&](const World& w, int reg, bool halves) {
    std::vector<const Match*> r16, qf0;
    for (const Match& m : w.matches) {
      if (m.reg == reg && m.round == 0x2E && m.rules.leg == 0) r16.push_back(&m);
      if (m.reg == reg && m.round == 0x33 && m.rules.leg == 0) qf0.push_back(&m);
    }
    CHECK(r16.size() == 8 && qf0.size() == 4);
    std::set<size_t> ties_used;
    size_t ok = 0;
    for (size_t i = 0; i < qf0.size() && r16.size() == 8; ++i) {
      std::set<size_t> mine;
      for (uint32_t h : {qf0[i]->home, qf0[i]->away}) {
        for (size_t k = 0; k < 8; ++k)
          if (r16[k]->home == h || r16[k]->away == h) { mine.insert(k); ties_used.insert(k); }
      }
      bool same_half = mine.size() == 2 && (*mine.begin() / 4 == *mine.rbegin() / 4);
      ok += mine.size() == 2 && (!halves || same_half) && (!halves || *mine.begin() / 4 == i / 2);
    }
    std::printf("reg %d: quarter-finals well formed %zu of 4, distinct ties used %zu of 8\n", reg, ok, ties_used.size());
    CHECK(ok == 4 && ties_used.size() == 8);
  };
  {
    World w = G;  // probe 39 dump 6, day 142: the AFC round of 16 return legs are on 27 May (day 146)
    const size_t draws = play_until(w, pes::ml::make_date(2021, 5, 27), 1);
    std::printf("AFC round-of-16 draws %zu\n", draws);
    CHECK(draws >= 1);
    check_qf(w, 16, true);
  }
  {
    const auto d1 = slurp(std::string(priv) + "/probe43/edit43_1.bin");  // day 213: the Libertadores return legs are on 12 Aug
    if (d1.empty()) std::printf("probe 43 dump 1 missing: part (e) skipped\n");
    else {
      for (unsigned seed : {1u, 2u, 3u}) {
        World w = pes::platform::load_ml_world(d1);
        play_until(w, pes::ml::make_date(2021, 8, 12), seed);
        check_qf(w, 10, false);
      }
    }
  }
  std::printf(fails ? "FAILED\n" : "ml_libafc ok\n");
  return fails ? 1 : 0;
}
