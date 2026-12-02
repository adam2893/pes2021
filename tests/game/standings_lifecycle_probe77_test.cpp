// B5 standings, plan criterion 4c/4d (private-reference/b5/plan_standings.md): generation of the competition slots by the shared update
// path, checked forward from one probe 77 capture to the next. The World of dump n gets every match that holds a result in dump n + 1 but
// not in dump n (the game's own results: this checks the slot writer, not our match sim), applied in (day, record) order through
// update_competition_slots; then every team's 15 slots must equal dump n + 1's.
// Pairs (probe 77 days): 1-2 (51-64, 557 results) and 5-6 (174-175, 70 results): match days only, no slot allocation, split carry, season
// reset or record purge in between. (2-3 holds no new result; 4-5 also allocates slots for 10 regulations and resets reg 108; 6-7 resets
// season-end regulations: they join when allocation and reset are ported.)
// Skips (77) without PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "ml/standings_world.h"
#include "pc/editdata.h"

namespace {
std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
bool same(const pes::competition::CompetitionSlot& a, const pes::competition::CompetitionSlot& b) {
  return a.reg == b.reg && a.points == b.points && a.played == b.played && a.wins == b.wins && a.draws == b.draws && a.losses == b.losses &&
         a.away_wins == b.away_wins && a.goals_for == b.goals_for && a.goals_against == b.goals_against && a.away_goals == b.away_goals;
}
}  // namespace

int main(int argc, char** argv) {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) { std::printf("PES_PRIVATE needed, skipped\n"); return 77; }
  const bool verbose = argc > 1;
  const std::string dir = std::string(priv) + "/probe77/cap/edit77_";
  bool ok = true;
  for (const auto [n0, n1] : {std::pair{1, 2}, {5, 6}}) {
    const auto e0 = slurp(dir + std::to_string(n0) + ".bin"), e1 = slurp(dir + std::to_string(n1) + ".bin");
    if (e0.empty() || e1.empty()) { std::printf("FAIL: probe 77 dumps %d/%d missing\n", n0, n1); return 1; }
    pes::ml::World w = pes::platform::load_ml_world(e0);
    const pes::ml::World next = pes::platform::load_ml_world(e1);
    std::map<uint32_t, const pes::ml::Match*> before;
    for (const auto& m : w.matches) before[m.record] = &m;
    std::vector<const pes::ml::Match*> news;
    for (const auto& m : next.matches) {
      if (!m.recorded) continue;
      const auto it = before.find(m.record);
      if (it != before.end() && it->second->recorded) continue;
      news.push_back(&m);
    }
    std::stable_sort(news.begin(), news.end(), [](const pes::ml::Match* a, const pes::ml::Match* b) { return pes::ml::day_number(a->date) < pes::ml::day_number(b->date); });
    for (const pes::ml::Match* m : news) pes::ml::update_competition_slots(w, *m, pes::ml::SlotUpdateSource::Record);
    int teams_differ = 0, slots_checked = 0;
    for (size_t i = 0; i < w.teams.size() && i < next.teams.size(); ++i)
      for (size_t k = 0; k < pes::competition::kCompetitionSlots; ++k) {
        const auto &a = w.teams[i].competitions[k], &b = next.teams[i].competitions[k];
        slots_checked += b.reg != pes::competition::kFreeCompetitionSlot;
        if (same(a, b)) continue;
        ++teams_differ;
        if (verbose)
          std::printf("  team %u slot %zu: model reg %u pts %u p %u w %u d %u l %u aw %u gf %d ga %d ag %d | game reg %u pts %u p %u w %u d %u l %u aw %u gf %d ga %d ag %d\n",
                      w.teams[i].handle >> 14, k, a.reg, a.points, a.played, a.wins, a.draws, a.losses, a.away_wins, a.goals_for, a.goals_against,
                      a.away_goals, b.reg, b.points, b.played, b.wins, b.draws, b.losses, b.away_wins, b.goals_for, b.goals_against, b.away_goals);
      }
    std::printf("dumps %d -> %d: %zu new results, %d used slots, %d slots differ\n", n0, n1, news.size(), slots_checked, teams_differ);
    ok &= teams_differ == 0 && !news.empty();
  }
  std::printf("%s\n", ok ? "standings_lifecycle_probe77 ok" : "FAIL");
  return ok ? 0 : 1;
}
