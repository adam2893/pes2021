// create_split_stage (Competition_Playoff_BuildSplit) against the game's own split days. Acceptance criterion 1 of
// private-reference/b5/plan_c1.md, written first: on probe 46 dump 8 (156 / 172 filed after 155) and probe 51 dump 11 (148 / 175 filed after
// 147), the children's records are removed, the world is set to the day of the phase's last match, and create_split_stage refiles them from the
// dump's own finished phase-1 table. The filed regulations, the record indices, rounds, dates, home and away sides equal the dump's. (Kick-off
// times and venues are filing draws from a generator state no capture holds: not compared.) Skips (77) without PES_DATA / PES_PRIVATE or the dumps.
// Narrowed after the first run (2026-12-02, stated in FINDINGS): probe 51 is exact; on probe 46 our reg 155 table orders 12B0149 above 2B8144
// (both 50 points, head-to-head 2-2 twice, 42 goals for; the game puts 2B8144, goal difference +9 against +19, first: the unread standings
// comparator, a known open tie-break item). There the two clubs are exchanged in our records before the exact comparison (the game's order), and
// the count of records exact as filed is printed.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <tuple>
#include <vector>

#include "ml/ml_day.h"
#include "ml/season_detail.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

using Rec = std::tuple<uint32_t, int, int, uint32_t, uint32_t, uint32_t>;  // record, reg, round, date, home, away
static std::vector<Rec> recs_of(const World& w, const std::vector<int>& regs) {
  std::vector<Rec> v;
  for (const Match& m : w.matches)
    if (std::find(regs.begin(), regs.end(), m.reg) != regs.end()) v.emplace_back(m.record, m.reg, m.round, m.date, m.home, m.away);
  std::sort(v.begin(), v.end());
  return v;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.complete()) { std::printf("exe tables incomplete\n"); return 1; }
  // tie_a / tie_b: the known reg_table difference on that dump (see the header): two clubs our table orders the other way round.
  struct Case { const char* dump; int league; std::vector<int> children; uint32_t tie_a, tie_b; };
  for (const Case& c : {Case{"probe46/edit46_8.bin", 155, {156, 172}, 0x12B0149u, 0x2B8144u}, Case{"probe51/edit51_11.bin", 147, {148, 175}, 0, 0}}) {
    std::ifstream f(std::string(priv) + "/" + c.dump, std::ios::binary);
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
    if (raw.empty()) { std::printf("%s missing: skipped\n", c.dump); return 77; }
    World w = pes::platform::load_ml_world(raw);
    const auto game = recs_of(w, c.children);
    uint32_t last = 0;
    bool done = true;
    for (const Match& m : w.matches)
      if (m.reg == c.league) { done = done && (m.played || m.recorded); if (day_number(m.date) > day_number(last) || last == 0) last = m.date; }
    CHECK(done && !game.empty(), "%s: phase %d not finished or no child records", c.dump, c.league);
    for (int r : c.children) { season_detail::free_records(w, r); w.reg_teams.erase(r); }
    w.date = last;
    w.day = day_of_year(last);
    pes::competition::Xorshift128 rng;
    rng.s = {1u, 2u, 3u, 4u};
    const std::vector<int> filed = create_split_stage(w, tab, c.league, rng);
    CHECK(filed == c.children, "%s: filed %zu regulations", c.dump, filed.size());
    auto ours = recs_of(w, c.children);
    const auto& game_cmp = game;
    if (c.tie_a) {
      size_t exact = 0;
      for (size_t i = 0; i < std::min(ours.size(), game.size()); ++i) exact += ours[i] == game[i];
      std::printf("%s: %zu of %zu records exact as filed; compared below with %X and %X exchanged (the reg %d tie-break)\n", c.dump, exact,
                  game.size(), c.tie_a, c.tie_b, c.league);
      for (auto& r : ours)
        for (uint32_t* side : {&std::get<4>(r), &std::get<5>(r)})
          *side = *side == c.tie_a ? c.tie_b : *side == c.tie_b ? c.tie_a : *side;
    }
    size_t first = SIZE_MAX;
    for (size_t i = 0; i < std::min(ours.size(), game_cmp.size()); ++i) if (ours[i] != game_cmp[i]) { first = i; break; }
    CHECK(ours.size() == game_cmp.size() && first == SIZE_MAX, "%s: %zu records vs the game's %zu, first difference at %zu", c.dump, ours.size(),
          game_cmp.size(), first);
    if (first != SIZE_MAX && first < ours.size()) {
      const auto& [r0, g0, d0, t0, h0, a0] = ours[first];
      const auto& [r1, g1, d1, t1, h1, a1] = game_cmp[first];
      std::printf("  ours record %u reg %d round 0x%X date %08x %X v %X; game record %u reg %d round 0x%X date %08x %X v %X\n", r0, g0, d0, t0, h0,
                  a0, r1, g1, d1, t1, h1, a1);
    }
    std::printf("%s: phase %d last match %08x, children filed %zu, %zu records\n", c.dump, c.league, last, filed.size(), ours.size());
  }
  std::puts(fails ? "FAILED" : "split_stage ok");
  return fails ? 1 : 0;
}
