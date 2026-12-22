// The CPU clubs' pass on the first day of an August-start career (capture row 30; ComAgent_DailyClubPass 0x140F2EAF0 with window status 2,
// ml::run_until) against probe 115's career (club 107, created 1 July 2020, dumped on 1 August 2020). Expected:
//   1. The created career's club squads differ from the game's 1 August squads before the pass, and equal them in every club after it.
//      The generator is the game's 1 July state advanced 13,361 draws (the July days, not reproduced; the position was found by trying every
//      one up to the game's 1 August state), and after the pass it equals the game's 1 August state.
//      The same for careers 2 and 3 of the probe (lowest transfer frequency and easiest negotiation; first window Disabled), from the same position:
//      no setting enters this pass.
//   2. ml::run_until runs the pass once, on the step that reaches 1 August, with either transfer model, and not on the next step.
//   3. With "1st window transfers" Disabled (career 3) nobody else moves until 31 August but the players one short club takes on the first day the
//      game stops on: the same club and as many players as in the game, with either transfer model.
//   4. The same setting in a career that starts in January (no capture: the rule only): next to no deals in January, against many with the window open.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/season_run.h"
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
  int frequency, negotiation;
  bool first_window;
  uint32_t stops;
  size_t deals;
  std::array<uint32_t, 4> july, august;
};
static const Career kCareers[] = {
    {"edit115_t2n2w1s0_20200801.bin", 2, 2, true, 0, 25, {0x25aa7678, 0x758d52d2, 0x139d68ac, 0xbb22845b}, {0x26984ad6, 0x8d323a83, 0x88c429bd, 0x0f2b3b8f}},
    {"c2/edit115_t0n0w1s1_20200801.bin", 0, 0, true, 1, 24, {0x4a8e5f3b, 0x4f91de69, 0x837b5a4e, 0x406395c7}, {0xcaf46584, 0x748450cd, 0x0d9b692e, 0x446393ea}},
    {"c3/edit115_t2n2w0s0_20200801.bin", 2, 2, false, 0, 23, {0xdec8096a, 0x8e995cc4, 0x24bed319, 0xa7b20913}, {0x063304c6, 0xa489a3a0, 0xb7992f3f, 0xf57ef4c7}},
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
    ml::World w = platform::construct_world(fs, exe, 107, 0x049DA7B3, ml::World{}, cs).world;
    const ml::World game = load(out + c.dump);
    w.date = august;
    w.day = ml::day_of_year(august);
    w.august_start = false;
    competition::Xorshift128 rng;
    rng.s = c.july;
    for (int k = 0; k < 13361; ++k) rng.next();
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
  }

  // ---- 2 ----
  for (const bool agents : {false, true}) {
    ml::World w = created.world;
    competition::Xorshift128 rng = created.rng;
    ml::MlOptions o;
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
