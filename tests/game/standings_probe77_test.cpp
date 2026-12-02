// B5 standings, plan criterion 4a (private-reference/b5/plan_standings.md): every sorted ordinary league table of probe 77's 8 runtime
// dumps reproduced from World data alone. The runtime dump gives only each table's member clubs and the game's result (order and
// positions); the rows start in team-id order, the criteria come from the regulation row's mode (regulation_criteria, checked against the
// runtime table's own list), the statistics from the loaded competition slots and head-to-head from the World's match records.
// Runtime block layout (research reference, private-reference/probe77/sort77.cpp): per regulation 0xB4 bytes, two (tag, 20 object index)
// lists of 0x58 at +4; objects of 0x187C from offset 18000; table at object +0x318 (rows of 0x14: handle, position), row count +0x3C0,
// criteria +0x790 (count +0x7B8). Not covered: the aggregates (type 6) and never-sorted tables (positions -1).
// Skips (77) without PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>

#include "ml/regulation_queries.h"
#include "ml/standings_world.h"
#include "pc/editdata.h"

namespace {
std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
template <class T> T rd(const std::vector<uint8_t>& b, size_t o) { T v; std::memcpy(&v, &b[o], sizeof v); return v; }
}  // namespace

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) { std::printf("PES_PRIVATE needed, skipped\n"); return 77; }
  int tables = 0, exact = 0, criteria_same = 0, no_slot = 0, unsorted = 0, date_rule = 0;
  for (int n = 1; n <= 8; ++n) {
    const std::string dir = std::string(priv) + "/probe77/cap/";
    const auto e = slurp(dir + "edit77_" + std::to_string(n) + ".bin");
    const auto b = slurp(dir + "rt77_" + std::to_string(n) + ".bin");
    if (e.empty() || b.empty()) { std::printf("FAIL: probe 77 dump %d missing\n", n); return 1; }
    const pes::ml::World w = pes::platform::load_ml_world(e);
    for (int r = 0; r < 100; ++r) {
      const size_t base = size_t(r) * 0xB4;
      int cur = -1;
      uint16_t best = 0;
      for (int j = 0; j < 2; ++j) {
        const uint16_t tag = rd<uint16_t>(b, base + 4 + j * 0x58 + 4);
        if (tag != 0xFFFF && (cur < 0 || tag > best)) { cur = j; best = tag; }
      }
      if (cur < 0) continue;
      for (int k = 0; k < 20; ++k) {
        const uint32_t idx = rd<uint32_t>(b, base + 4 + cur * 0x58 + 8 + 4 * k);
        if (idx == 0xFFFFFFFFu) break;
        if (idx >= 600) continue;
        const size_t o = 18000 + size_t(idx) * 0x187C, T = o + 0x318;
        const int reg = rd<uint16_t>(b, o);
        const auto* rw = pes::ml::reg_of(w, reg);
        const uint32_t count = rd<uint32_t>(b, T + 0x3C0);
        if (!rw || rw->type != 1 || count < 2 || count > 48) continue;
        std::vector<uint32_t> teams;
        std::vector<int> game_pos;
        bool slots = true, sorted = true;
        for (uint32_t i = 0; i < count; ++i) {
          const uint32_t h = rd<uint32_t>(b, T + i * 0x14);
          teams.push_back(h);
          game_pos.push_back(int(rd<uint32_t>(b, T + i * 0x14 + 4)));
          sorted &= game_pos.back() != -1;
          slots &= (h & 0x3FFF) < w.teams.size() && pes::ml::competition_slot(w.teams[h & 0x3FFF], reg) != nullptr;
        }
        if (!slots) { ++no_slot; continue; }
        if (!sorted) { ++unsorted; continue; }
        ++tables;
        std::vector<int> game_crit;
        for (uint32_t c = 0; c < std::min<uint32_t>(rd<uint32_t>(b, T + 0x7B8), 10); ++c) game_crit.push_back(int(rd<uint32_t>(b, T + 0x790 + 4 * c)));
        criteria_same += pes::ml::regulation_criteria(w, reg) == game_crit;
        std::vector<uint32_t> start = teams;
        std::sort(start.begin(), start.end(), [](uint32_t a, uint32_t c) { return (a >> 14) < (c >> 14); });
        auto rows = pes::ml::standings_rows(w, reg, start);
        date_rule += pes::ml::sort_regulation_standings(w, reg, rows).date_rule_runs;
        bool same = true;
        for (uint32_t i = 0; i < count; ++i) same &= rows[i].team == teams[i] && rows[i].position == game_pos[i];
        exact += same;
        if (!same) std::printf("dump %d reg %d: order or positions differ\n", n, reg);
      }
    }
  }
  std::printf("tables %d: exact %d, criteria list equal %d; skipped: no slot %d, never sorted %d; criterion-12 runs %d\n", tables, exact,
              criteria_same, no_slot, unsorted, date_rule);
  // 594: the table instances sort77 checked (FINDINGS "B5 standings comparator"); a different count means the selection drifted.
  const bool ok = tables == 594 && exact == tables && criteria_same == tables && date_rule == 0;
  std::printf("%s\n", ok ? "standings_probe77 ok" : "FAIL");
  return ok ? 0 : 1;
}
