// S1d N1: the manager's message store (World::messages, EditData +0x1819548). Acceptance criteria, written first:
//  1. Loader, probe 40 dump 19: 200 slots; 79 live (id != 0xFF), every live id 0x1B; probe 45 dump 19: 68 live with ids 0x1B (66),
//     0x3F and 0x46 (docs/s1d-inventory.md).
//  2. save_career then load_world gives the same 200 records, field for field.
// Needs PES_PRIVATE; skips otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "ml/world_save.h"
#include "pc/editdata.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static bool same(const pes::ml::World::Message& x, const pes::ml::World::Message& y) {
  return x.id == y.id && x.a == y.a && x.b == y.b && x.c == y.c && x.team == y.team && x.w20 == y.w20 && x.pad22 == y.pad22 &&
         x.w24 == y.w24 && x.w28 == y.w28 && x.w2a == y.w2a && x.w2c == y.w2c && x.w30 == y.w30 && x.pad32 == y.pad32 && x.date == y.date;
}

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) {
    std::printf("PES_PRIVATE not set: skipped\n");
    return 77;
  }
  auto load = [&](const std::string& rel) {
    const auto e = slurp(std::string(priv) + "/" + rel);
    if (e.empty()) { std::printf("missing %s\n", rel.c_str()); std::exit(1); }
    return pes::platform::load_ml_world(e);
  };
  // 1.
  const pes::ml::World w40 = load("probe40/edit40_19.bin");
  std::map<uint32_t, int> ids40;
  for (const auto& m : w40.messages) if (m.id != 0xFF) ++ids40[m.id];
  CHECK(w40.messages.size() == 200 && ids40.size() == 1 && ids40[0x1B] == 79);
  const pes::ml::World w45 = load("probe45/edit45_19.bin");
  std::map<uint32_t, int> ids45;
  for (const auto& m : w45.messages) if (m.id != 0xFF) ++ids45[m.id];
  CHECK(ids45.size() == 3 && ids45[0x1B] == 66 && ids45[0x3F] == 1 && ids45[0x46] == 1);
  // 2.
  const pes::ml::WorldSave back = pes::ml::load_world(pes::ml::save_career(w45));
  bool eq = back.world.messages.size() == w45.messages.size();
  for (size_t i = 0; eq && i < w45.messages.size(); ++i) eq = same(back.world.messages[i], w45.messages[i]);
  CHECK(eq);
  std::printf("probe 40: %zu slots, %d live; probe 45: %zu ids; round trip %s\n", w40.messages.size(), ids40[0x1B], ids45.size(), eq ? "equal" : "DIFFERS");
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
}
