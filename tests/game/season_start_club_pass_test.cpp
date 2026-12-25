// The CPU clubs' pass on the first day of an August-start career (capture row 30; ComAgent_DailyClubPass 0x140F2EAF0 with window status 2,
// ml::run_until) against probe 115's career (club 107, created 1 July 2020, dumped on 1 August 2020). Expected:
//   1. The created career's club squads differ from the game's 1 August squads before the pass, and equal them in every club after it.
//      The generator is the game's 1 July state (dumped inside the setup, after the growth step) advanced 13,361 draws: 550 of the setup's
//      scouting pass, 6 before the season build (probe 65b) and 12,805 of the season build (probe 61). The July days draw nothing. After the
//      pass it equals the game's 1 August state.
//      The same for careers 2 and 3 of the probe (lowest transfer frequency and easiest negotiation; first window Disabled), from the same position:
//      no setting enters this pass.
//      The whole step: ml::run_until goes from 1 July to 1 August in one step, with the same deals and the game's 1 August generator, one
//      accrual in finance item 1 (43) and the game's message 0x54. Career 1 is built from its own seed (its 1 July generator stepped back to
//      the seeded state), so its season build ends on the captured position and every compared field of the World equals the game's 1 August
//      dump, but the two the loader does not take from a dump. Careers 2 and 3 were created later in the same process and have no seed of their own.
//   2. ml::run_until runs the pass once, on the step that reaches 1 August, with either transfer model, and not on the next step.
//   3. With "1st window transfers" Disabled (career 3) nobody else moves until 31 August but the players one short club takes on the first day the
//      game stops on: the same club and as many players as in the game, with either transfer model.
//      With the original search on, exact (T7 W1, scout::run_agents_driver_step): the short club is still short after the pass of 1 August, and
//      the search in ML_DayDriver the same day finds the two players the game gave it, 7511 and 7958, from the game's 1 August generator
//      with the pass's players marked in the index. Every squad then equals the game's on 21 August. Without the marks, or without the
//      second search on that day, other players join.
//   4. The same setting in a career that starts in January (no capture: the rule only): next to no deals in January, against many with the window open.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/scene_automation.h"
#include "ml/season_run.h"
#include "ml/world_diff.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_pass.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

// Clubs whose squads (as sets of players) differ.
static size_t clubs_different(const ml::World& a, const ml::World& b, size_t& clubs) {
  size_t n = 0;
  clubs = 0;
  for (const ml::Team& x : a.teams) {
    if (!ml::is_club_team(x)) continue;
    const ml::Team* y = b.team_of(x.handle);
    ++clubs;
    std::vector<uint32_t> p = x.roster, q = y ? y->roster : std::vector<uint32_t>{};
    std::sort(p.begin(), p.end());
    std::sort(q.begin(), q.end());
    if (p != q) ++n;
  }
  return n;
}

static ml::World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> dump((std::istreambuf_iterator<char>(f)), {});
  return dump.empty() ? ml::World{} : platform::load_ml_world(dump);
}

// One recorded career of probe 115: its settings, its 1 August 2020 dump, and the generator at the 1 July and 1 August dumps.
struct Career {
  const char* dump;
  uint32_t seed;  // 0: not known
  int frequency, negotiation;
  bool first_window;
  uint32_t stops;
  size_t deals;
  std::array<uint32_t, 4> july, august;
};
static const Career kCareers[] = {
    {"edit115_t2n2w1s0_20200801.bin", 0x11956816, 2, 2, true, 0, 25, {0x25aa7678, 0x758d52d2, 0x139d68ac, 0xbb22845b}, {0x26984ad6, 0x8d323a83, 0x88c429bd, 0x0f2b3b8f}},
    {"c2/edit115_t0n0w1s1_20200801.bin", 0, 0, 0, true, 1, 24, {0x4a8e5f3b, 0x4f91de69, 0x837b5a4e, 0x406395c7}, {0xcaf46584, 0x748450cd, 0x0d9b692e, 0x446393ea}},
    {"c3/edit115_t2n2w0s0_20200801.bin", 0, 2, 2, false, 0, 23, {0xdec8096a, 0x8e995cc4, 0x24bed319, 0xa7b20913}, {0x063304c6, 0xa489a3a0, 0xb7992f3f, 0xf57ef4c7}},
};

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string out = std::string(priv) + "/probe115/out/";
  for (const Career& c : kCareers)
    if (!std::ifstream(out + c.dump)) { std::printf("probe 115 dump missing: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const ml::MlTables t = platform::read_ml_tables(exe);
  vfs::Vfs fs;
  fs.mount_game(data);
  const uint32_t august = ml::make_date(2020, 8, 1);
  const auto created = platform::construct_world(fs, exe, 107, 0x049DA7B3, ml::World{}, {136021, 2, true});
  CHECK(created.world.august_start && created.world.date == ml::make_date(2020, 7, 1) && created.world.duty_from == august);

  // ---- 1 ----
  for (const Career& c : kCareers) {
    platform::CareerSettings cs{136021, 2, true};
    cs.transfer_frequency = c.frequency;
    cs.negotiation = c.negotiation;
    cs.first_window = c.first_window;
    cs.stops = c.stops;
    const auto made = platform::construct_world(fs, exe, 107, c.seed ? c.seed : 0x049DA7B3, ml::World{}, cs);
    const ml::World game = load(out + c.dump);
    competition::Xorshift128 rng;
    rng.s = c.july;
    for (int k = 0; k < 13361; ++k) rng.next();
    if (c.seed) CHECK(made.rng.s == rng.s);
    {
      ml::World step = made.world;
      competition::Xorshift128 g = rng;
      ml::MlOptions o = ml::career_options(step);
      o.scene_answer = ml::first_answer();
      ml::career_loaded(step, t, o);
      const auto rep = ml::run_until(step, t, g, august, o);
      CHECK(rep.steps == 1 && rep.preseason_deals == c.deals && g.s == c.august);
      CHECK(step.finance.items[1] == 43 && game.finance.items[1] == 43);
      size_t posts = 0;
      for (const ml::World::Message& m : step.messages) {
        if (m.id == 0xFF) continue;
        ++posts;
        CHECK(m.id == 0x54 && std::count(game.messages.begin(), game.messages.end(), m) == 1);
      }
      CHECK(posts == 1);
      for (const auto& f : ml::compare_worlds(game, step).fields) {
        if (f.same() || f.field == "calendar.day_matches" || f.field == "finance.step") continue;  // not taken from a dump
        if (!c.seed && f.cls == ml::FieldClass::Drawn) continue;
        std::printf("%s: %s: %zu of %zu equal\n", c.dump, f.field.c_str(), f.equal, f.compared);
        CHECK(!"a field differs from the game's on 1 August");
      }
    }
    ml::World w = made.world;
    w.date = august;
    w.day = ml::day_of_year(august);
    w.august_start = false;
    ml::MlOptions agents;
    agents.scene_answer = ml::first_answer();
    agents.agent_transfers = true;
    if (!c.first_window) ml::career_loaded(w, t, agents);  // the persistent index of the exact check below, built before the pass
    size_t clubs = 0;
    const size_t before = clubs_different(w, game, clubs);
    const auto rep = scout::run_creation_club_pass(w, t, rng);
    const size_t after = clubs_different(w, game, clubs);
    std::printf("%s: status %d, %zu planned, %zu deals, %zu refused; clubs with another squad than the game's: %zu before, %zu after, of %zu\n", c.dump,
                rep.window_status, rep.planned, rep.deals.size(), rep.refused, before, after, clubs);
    for (const std::string& s : rep.issues) std::printf("issue: %s\n", s.c_str());
    CHECK(rep.window_status == 2 && rep.deals.size() == c.deals && rep.issues.empty());
    CHECK(before > 0 && after == 0 && clubs > 500);
    CHECK(rng.s == c.august);
    if (c.first_window) continue;
    // 3, exact: the step from 1 August, then on to 21 August
    scout::Searcher index(w, t, rng);  // as ml::run_until after the pass
    for (const auto& cs : rep.searches) for (const auto& r : cs.results) index.mark_used(r.player);
    const auto squad = [&](const ml::World& x) { auto r = x.team_of(1595u << 14 | 279u)->roster; std::sort(r.begin(), r.end()); return r; };
    auto want = squad(w);
    want.insert(want.end(), {7511u, 7958u});
    std::sort(want.begin(), want.end());
    ml::DayReport day;
    ml::run_day(w, t, rng, &day, agents);
    std::printf("first window disabled: %zu deals in the day driver of 1 August\n", day.agent_deals);
    CHECK(day.agent_deals == 2 && squad(w) == want);
    ml::run_until(w, t, rng, ml::make_date(2020, 8, 21), agents);
    const size_t left = clubs_different(w, load(out + "c3/edit115_t2n2w0s0_20200821.bin"), clubs);
    std::printf("first window disabled: clubs with another squad than the game's on 21 August: %zu of %zu\n", left, clubs);
    CHECK(left == 0);
  }

  // ---- 2 ----
  for (const bool agents : {false, true}) {
    ml::World w = created.world;
    competition::Xorshift128 rng = created.rng;
    ml::MlOptions o;
    o.scene_answer = ml::first_answer();
    o.agent_transfers = agents;
    ml::career_loaded(w, t, o);
    const auto july = ml::run_until(w, t, rng, ml::make_date(2020, 7, 31), o);
    const auto first = ml::run_until(w, t, rng, august, o);
    std::printf("agents %d: deals before 1 August %zu, on the step to 1 August %zu\n", int(agents), july.preseason_deals, first.preseason_deals);
    CHECK(july.preseason_deals == 0 && w.date == august && !w.august_start);
    CHECK(first.preseason_deals > 0);
  }

  // ---- 3 ----
  const ml::World closed = load(out + kCareers[2].dump);
  CHECK(!closed.contract_gate);
  const auto moves = [&](const ml::World& to) {
    std::vector<uint32_t> buyers;
    for (const ml::Team& x : to.teams) {
      if (!ml::is_club_team(x)) continue;
      const ml::Team* y = closed.team_of(x.handle);
      for (uint32_t p : x.roster) if (!y || std::find(y->roster.begin(), y->roster.end(), p) == y->roster.end()) buyers.push_back(x.handle >> 14);
    }
    return buyers;
  };
  const std::vector<uint32_t> game_buyers = moves(load(out + "c3/edit115_t2n2w0s0_20200831.bin"));
  CHECK((game_buyers == std::vector<uint32_t>{1595, 1595}));
  for (const bool agents : {false, true}) {
    ml::World w = closed;
    competition::Xorshift128 rng;
    rng.s = kCareers[2].august;
    ml::MlOptions o;
    o.scene_answer = ml::first_answer();
    o.agent_transfers = agents;
    ml::career_loaded(w, t, o);
    ml::run_until(w, t, rng, ml::make_date(2020, 8, 31), o);
    const auto b = moves(w);
    std::printf("first window disabled, agents %d: players who joined a club from 1 to 31 August: %zu, buyers", int(agents), b.size());
    for (uint32_t x : b) std::printf(" %u", x);
    std::printf("\n");
    CHECK(b == game_buyers);
  }

  // ---- 4 ----
  for (const bool agents : {false, true}) {
    size_t deals[2] = {};
    for (const bool open : {false, true}) {
      platform::CareerSettings cs;
      cs.budget_level = 2;
      cs.first_window = open;
      auto c = platform::construct_world(fs, exe, 136, 0x049DA7B3, ml::World{}, cs);
      CHECK(c.world.date == ml::make_date(2020, 1, 1));
      ml::MlOptions o;
      o.scene_answer = ml::first_answer();
      o.agent_transfers = agents;
      ml::career_loaded(c.world, t, o);
      ml::run_until(c.world, t, c.rng, ml::make_date(2020, 1, 31), o, [&](const ml::RunEvent& e, const ml::World&, const competition::Xorshift128&) {
        if (e.stage == ml::RunStage::AfterDay) deals[open] += e.day->agent_deals;
      });
    }
    std::printf("January start, agents %d: deals from 2 to 31 January %zu with the first window disabled, %zu enabled\n", int(agents), deals[0], deals[1]);
    CHECK(deals[0] * 10 < deals[1]);
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
