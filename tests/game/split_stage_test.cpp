// The split leagues' second phases (Competition_Playoff_BuildSplit; private-reference/b5/plan_c1.md) against the game's own split days:
// probe 46 dump 8 (156 / 172 filed after 155) and probe 51 dump 11 (148 / 175 filed after 147). In each dump the children's records are
// removed, the world is set to the day of the phase's last match, and the children are filed again. Compared exactly with the dump: the
// regulations filed, and every record's index, regulation, round, date, home and away side. (Kick-off times and venues are filing draws from
// a generator state no capture holds: not compared.) Skips (77) without PES_DATA / PES_PRIVATE or the dumps.
//
// Two modes, two ctests, both exact:
//  - component (ctest split_stage): split_stage_lists + file_split_stage fed the game's ordered standings. The game's live standings are not
//    in any dump; the only capture of their order is the children's stored lists (SetEntrants keeps the order dealt), so the standings given
//    are those lists concatenated in period order. This checks the dealing boundaries (+0x30C & 0x7F per child, period order, the dealt
//    total), the filing order and the record shape; it does not check the standings, by construction.
//  - e2e (ctest split_stage_e2e): create_split_stage with our own standings (reg_table). Was a tracked known failure (on probe 46 the old
//    match-based table ordered 0x12B0149 above 0x2B8144 in reg 155, the game the other way round; FINDINGS "B5 tie-break evidence"); passes
//    since reg_table reads the slots and sorts with the game's comparator (B5 standings step 5). No exception is fitted for this pair.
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

int main(int argc, char** argv) {
  const bool e2e = argc > 1 && std::string(argv[1]) == "e2e";
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.complete()) { std::printf("exe tables incomplete\n"); return 1; }
  struct Case { const char* dump; int league; std::vector<int> children; };
  for (const Case& c : {Case{"probe46/edit46_8.bin", 155, {156, 172}}, Case{"probe51/edit51_11.bin", 147, {148, 175}}}) {
    std::ifstream f(std::string(priv) + "/" + c.dump, std::ios::binary);
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
    if (raw.empty()) { std::printf("%s missing: skipped\n", c.dump); return 77; }
    World w = pes::platform::load_ml_world(raw);
    const auto game = recs_of(w, c.children);
    std::vector<uint32_t> game_order;  // the game's standings order as far as the children's lists show it
    for (int r : c.children) {
      const auto it = w.reg_teams.find(r);
      if (it != w.reg_teams.end()) game_order.insert(game_order.end(), it->second.begin(), it->second.end());
    }
    uint32_t last = 0;
    bool done = true;
    for (const Match& m : w.matches)
      if (m.reg == c.league) { done = done && (m.played || m.recorded); if (last == 0 || day_number(m.date) > day_number(last)) last = m.date; }
    CHECK(done && !game.empty() && !game_order.empty(), "%s: phase %d not finished, or no child records or lists", c.dump, c.league);
    for (int r : c.children) { season_detail::free_records(w, r); w.reg_teams.erase(r); }
    w.date = last;
    w.day = day_of_year(last);
    pes::competition::Xorshift128 rng;
    rng.s = {1u, 2u, 3u, 4u};
    std::vector<int> filed;
    if (e2e) {
      filed = create_split_stage(w, tab.competitions, c.league, rng);
    } else {
      const auto lists = split_stage_lists(w, c.league, game_order);
      size_t dealt = 0;
      for (const auto& [r, l] : lists) dealt += l.size();
      CHECK(dealt == game_order.size(), "%s: dealt %zu of the %zu clubs listed", c.dump, dealt, game_order.size());
      filed = file_split_stage(w, tab.competitions, lists, rng);
    }
    CHECK(filed == c.children, "%s: filed %zu regulations", c.dump, filed.size());
    const auto ours = recs_of(w, c.children);
    size_t first = SIZE_MAX, exact = 0;
    for (size_t i = 0; i < std::min(ours.size(), game.size()); ++i) {
      exact += ours[i] == game[i];
      if (first == SIZE_MAX && ours[i] != game[i]) first = i;
    }
    CHECK(ours.size() == game.size() && first == SIZE_MAX, "%s: %zu of %zu records exact (ours %zu), first difference at %zu", c.dump, exact,
          game.size(), ours.size(), first);
    if (first != SIZE_MAX && first < ours.size()) {
      const auto& [r0, g0, d0, t0, h0, a0] = ours[first];
      const auto& [r1, g1, d1, t1, h1, a1] = game[first];
      std::printf("  ours record %u reg %d round 0x%X date %08x %X v %X; game record %u reg %d round 0x%X date %08x %X v %X\n", r0, g0, d0, t0, h0,
                  a0, r1, g1, d1, t1, h1, a1);
    }
    std::printf("%s (%s): phase %d last match %08x, children filed %zu, %zu of %zu records exact\n", c.dump, e2e ? "e2e" : "component",
                c.league, last, filed.size(), exact, game.size());
  }
  std::puts(fails ? "FAILED" : "split_stage ok");
  return fails ? 1 : 0;
}
