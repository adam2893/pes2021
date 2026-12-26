// The August-start gates of the day step (session 133 audit, FINDINGS "Session 133"). While EditData +0x1795D25 is set, ML_DayDriver
// skips its regions D1 and D5 and ML_UserMatch_PostFlow skips ML_UserClub_DailyStep, so the step runs none of: the weekly young-player
// roll, the user points roll, the scout block, the post-match morale pass, the injury countdown and fatigue roll, the stamina recovery,
// the condition pass and the boost. The development sample does not run either: its caller 0x141329B90 returns while today is before the
// season start (probe 115: no player's progress changes in July and the generator does not move). The world is the probe 52 creation dump (Arsenal, 1 July 2020, flag set). Checks: no gated block
// runs before the season start and an injured or tired player keeps his values; the gated blocks run again after the clear; positive
// control: the same world with the flag cleared runs them, the countdown and the recovery from the first week. Needs PES_DATA and PES_PRIVATE (skips with 77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/season_run.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using pes::ml::Block;

namespace {

int failures = 0;
void check(bool ok, const char* what) {
  if (!ok) { std::printf("FAIL: %s\n", what); ++failures; }
}

// Gated blocks seen while stepping `steps` days (or until `until` is reached when set).
std::set<Block> run(pes::ml::World& w, const pes::ml::MlTables& tab, int steps, uint32_t until) {
  std::set<Block> seen;
  pes::ml::MlOptions opt;
  opt.on_block = [&](Block k, uint32_t, pes::competition::Xorshift128&) { seen.insert(k); };
  pes::competition::Xorshift128 rng;
  for (int k = 0; k < steps && (!until || pes::ml::date_before(w.date, until)); ++k) pes::ml::run_day(w, tab, rng, nullptr, opt);
  return seen;
}

}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.competitions.derbies = pes::platform::read_derbies(data);
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty() || !tab.complete()) { std::printf("probe 52 dump or exe tables missing: skipped\n"); return 77; }
  const pes::ml::World base = pes::platform::load_ml_world(e);
  const uint32_t start = pes::ml::make_date(2020, 8, 1);
  if (!base.august_start || base.season_start != start) { std::printf("FAIL: creation dump: flag not set or season start not 2020-08-01\n"); return 1; }
  const std::set<Block> gated = {Block::Weekly, Block::UserPoints, Block::Scout, Block::MonthPass, Block::Injury, Block::Condition, Block::Boost};

  // An injured and a tired club player (the first two records of the user's roster).
  pes::ml::World w = base;
  const pes::ml::Team* ut = w.user_team();
  if (!ut || ut->roster.size() < 2) { std::printf("FAIL: no user roster\n"); return 1; }
  const uint32_t hurt = ut->roster[0], tired = ut->roster[1];
  w.players[hurt].days_out = 40;
  w.players[tired].stamina = 50;

  // 1. Flag set: 1 July to the step that reaches 1 August.
  const std::set<Block> before = run(w, tab, 80, start);
  check(!pes::ml::date_before(w.date, start), "80 steps did not reach the season start");
  check(!w.august_start, "flag still set at the season start");
  for (Block b : gated)
    if (before.count(b)) { std::printf("  gated block %s ran while the flag was set\n", pes::ml::block_name(b)); check(false, "gated block ran"); }
  check(before.count(Block::DevSample) == 0, "the development sample ran before the season start");
  check(w.players[hurt].days_out == 40, "injury countdown ran while the flag was set");
  check(w.players[tired].stamina == 50, "stamina recovered while the flag was set");

  // 2. After the clear: the countdown, the recovery, the weekly roll, the points roll and the scout block run again.
  const std::set<Block> after = run(w, tab, 8, 0);
  for (Block b : {Block::Weekly, Block::UserPoints, Block::Scout, Block::DevSample})
    if (!after.count(b)) { std::printf("  %s did not run after the clear\n", pes::ml::block_name(b)); check(false, "block missing after the clear"); }
  check(w.players[hurt].days_out < 40, "injury countdown did not resume after the clear");
  // August has matches, so stamina moves both ways after the clear; it only has to move (the control shows the recovery itself).
  check(w.players[tired].stamina != 50, "stamina did not change after the clear");

  // 3. Positive control: the same start with the flag cleared runs the weekly roll, the points roll and the scout block in July.
  pes::ml::World c = base;
  c.august_start = false;
  c.players[hurt].days_out = 40;
  c.players[tired].stamina = 50;
  const std::set<Block> control = run(c, tab, 8, 0);
  for (Block b : {Block::Weekly, Block::UserPoints, Block::Scout})
    if (!control.count(b)) { std::printf("  control: %s did not run\n", pes::ml::block_name(b)); check(false, "control block missing"); }
  check(c.players[hurt].days_out < 40, "control: injury countdown did not run");
  check(c.players[tired].stamina > 50, "control: stamina did not recover");

  // 4. The season driver: no summer-window model day while the flag is set (the game's agent pass is in D1), so the CPU rosters
  // reach 31 July as created. The step to 1 August clears the flag and runs that day's club pass (probe 115: 25 CPU moves on 1 August 2020;
  // season_start_club_pass_test compares them), and from then on the window days run again.
  {
    pes::ml::World s = base;
    pes::competition::Xorshift128 rng;
    const pes::ml::RunReport r = pes::ml::run_until(s, tab, rng, pes::ml::make_date(2020, 7, 31));
    check(s.august_start, "flag cleared before the season start");
    check(r.preseason_deals == 0, "summer-window deals while the flag was set");
    size_t changed = 0;
    for (size_t k = 0; k < s.teams.size() && k < base.teams.size(); ++k)
      if (!base.teams[k].user && !base.teams[k].non_club && s.teams[k].roster != base.teams[k].roster) ++changed;
    if (changed) std::printf("  %zu CPU rosters changed before 1 August\n", changed);
    check(changed == 0, "CPU rosters changed while the flag was set");
    const pes::ml::RunReport first = pes::ml::run_until(s, tab, rng, start);
    check(!s.august_start && first.preseason_deals > 0, "no club pass on the step that clears the flag");
    const pes::ml::RunReport r2 = pes::ml::run_until(s, tab, rng, pes::ml::make_date(2020, 8, 15));
    check(r2.preseason_deals > 0, "no summer-window deals after the clear");
  }

  if (failures) return 1;
  std::printf("August-start gates: ok (ran to %04u-%02u-%02u)\n", w.date & 0xFFFF, w.date >> 16 & 0xFF, w.date >> 24);
  return 0;
}
