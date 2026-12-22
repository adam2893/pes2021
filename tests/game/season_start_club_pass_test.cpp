// The CPU clubs' pass on the first day of an August-start career (capture row 30; ComAgent_DailyClubPass 0x140F2EAF0 with window status 2,
// ml::run_until) against probe 115's career (club 107, created 1 July 2020, dumped on 1 August 2020). Expected:
//   1. The created career's club squads differ from the game's 1 August squads before the pass, and equal them in every club after it.
//      The generator is the game's 1 July state advanced 13,361 draws (the July days, not reproduced; the position was found by trying every
//      one up to the game's 1 August state), and after the pass it equals the game's 1 August state.
//   2. ml::run_until runs the pass once, on the step that reaches 1 August, with either transfer model, and not on the next step.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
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

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe115/out/edit115_t2n2w1s0_20200801.bin", std::ios::binary);
  const std::vector<uint8_t> dump((std::istreambuf_iterator<char>(f)), {});
  if (dump.empty()) { std::printf("probe 115 dump missing: skipped\n"); return 77; }
  const ml::World game = platform::load_ml_world(dump);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const ml::MlTables t = platform::read_ml_tables(exe);
  vfs::Vfs fs;
  fs.mount_game(data);
  const uint32_t august = ml::make_date(2020, 8, 1);
  const auto created = platform::construct_world(fs, exe, 107, 0x049DA7B3, ml::World{}, {136021, 2, true});
  CHECK(created.world.august_start && created.world.date == ml::make_date(2020, 7, 1) && created.world.duty_from == august);

  // ---- 1 ----
  {
    ml::World w = created.world;
    w.date = august;
    w.day = ml::day_of_year(august);
    w.august_start = false;
    competition::Xorshift128 rng;
    rng.s = {0x25aa7678, 0x758d52d2, 0x139d68ac, 0xbb22845b};  // probe 115, the 1 July 2020 dump's generator
    for (int k = 0; k < 13361; ++k) rng.next();
    size_t clubs = 0;
    const size_t before = clubs_different(w, game, clubs);
    const auto rep = scout::run_creation_club_pass(w, t, rng);
    const size_t after = clubs_different(w, game, clubs);
    std::printf("status %d, %zu planned, %zu deals, %zu refused; clubs with another squad than the game's: %zu before, %zu after, of %zu\n",
                rep.window_status, rep.planned, rep.deals.size(), rep.refused, before, after, clubs);
    for (const std::string& s : rep.issues) std::printf("issue: %s\n", s.c_str());
    CHECK(rep.window_status == 2 && rep.deals.size() == 25 && rep.issues.empty());
    CHECK(before > 0 && after == 0 && clubs > 500);
    CHECK((rng.s == std::array<uint32_t, 4>{0x26984ad6, 0x8d323a83, 0x88c429bd, 0x0f2b3b8f}));  // the 1 August dump's generator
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
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
