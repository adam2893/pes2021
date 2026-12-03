// B10: the user player table (World::training, EditData +0x1676324 + 0x493EC). Acceptance criteria, written first:
//  1. Loader, probe 40 edit40_1 (counts from private-reference/b10/table_fields_p40.txt): 82 slots; 78 occupied (player id != 0);
//     43 with kind != 0; every custom weight 0; every occupied key names a player record whose id matches the key's high dword.
//  2. Loader, every probe 40 dump: the counters never fall except to 0 (D2b's phase change), and +0x110 is 15 on 23 or 24 entries.
// Needs PES_PRIVATE (dumps are not in the repo); skips otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "pc/editdata.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) {
    std::printf("PES_PRIVATE not set: dump checks skipped\n");
    return 77;
  }
  auto load = [&](int k) {
    const auto e = slurp(std::string(priv) + "/probe40/edit40_" + std::to_string(k) + ".bin");
    if (e.empty()) { std::printf("missing probe40/edit40_%d.bin\n", k); std::exit(1); }  // fail closed: a required dump is absent
    return pes::platform::load_ml_world(e);
  };
  // 1.
  {
    const pes::ml::World w = load(1);
    int occupied = 0, kinds = 0, weights = 0, keys_ok = 0;
    for (const auto& t : w.training) {
      if (t.ref >> 32 == 0) continue;
      ++occupied;
      kinds += t.kind != 0;
      for (int8_t x : t.weights) weights += x != 0;
      const uint32_t idx = uint32_t(t.ref & 0xFFFF);
      keys_ok += idx < w.players.size() && w.players[idx].id30 == uint32_t(t.ref >> 32);
    }
    std::printf("probe 40 day 1: %zu slots, %d occupied, %d with a kind, %d keys resolve\n", w.training.size(), occupied, kinds, keys_ok);
    CHECK(w.training.size() == 82 && occupied == 78 && kinds == 43 && weights == 0 && keys_ok == occupied);
  }
  // 2.
  {
    std::vector<pes::ml::World::TrainingEntry> prev;
    for (int k = 1; k <= 20; ++k) {
      const auto e = slurp(std::string(priv) + "/probe40/edit40_" + std::to_string(k) + ".bin");
      if (e.empty()) continue;  // the probe's dump numbering has gaps
      const pes::ml::World w = pes::platform::load_ml_world(e);
      int at15 = 0;
      for (size_t i = 0; i < w.training.size(); ++i) {
        const auto& t = w.training[i];
        at15 += t.ref >> 32 != 0 && t.since_phase == 15;
        if (!prev.empty() && prev[i].ref == t.ref && t.ref >> 32 != 0) {
          CHECK(t.appearances >= prev[i].appearances);
          CHECK(t.since_phase >= prev[i].since_phase || t.since_phase == 0);
        }
      }
      CHECK(at15 == 23 || at15 == 24);
      prev = w.training;
    }
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
