// K6e: ml::fixture_records (the round fixture records at EditData +0xD65F64 and the regulations' +0x88 round index lists, derived from the
// World) against the BuildSeason return dumps of probes 58, 59 (Arsenal) and 60 (an Argentine club): every byte of all 2000 records and
// every regulation's +0x88 list. The World is the return dump's own (the creation build reproduces it exactly: season_creation_test).
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/fixture_records.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
uint32_t u32(const std::vector<uint8_t>& e, size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; }
void put32(std::vector<uint8_t>& b, size_t o, uint32_t v) { for (int k = 0; k < 4; ++k) b[o + k] = uint8_t(v >> (8 * k)); }
void put16(std::vector<uint8_t>& b, size_t o, uint32_t v) { b[o] = uint8_t(v); b[o + 1] = uint8_t(v >> 8); }

// One 0x208-byte record as the game lays it out: the clear template (0x140AF1DB0), then the derived fields.
std::vector<uint8_t> image(const ml::FixtureRecord* r) {
  std::vector<uint8_t> b(0x208, 0);
  put16(b, 0, r ? uint32_t(r->reg) : 0xFFFF);
  for (size_t k = 0; k < 16; ++k) {
    const ml::FixtureEntry e = r && k < r->entries.size() ? r->entries[k] : ml::FixtureEntry{};
    const size_t o = 4 + 0x20 * k;
    put32(b, o, e.home); put32(b, o + 4, e.away); put16(b, o + 8, e.id8); put16(b, o + 10, e.id10); put32(b, o + 12, e.word);
    for (size_t j = 0; j < 4; ++j) put32(b, o + 16 + 4 * j, e.link[j]);
  }
  put32(b, 0x204, r ? uint32_t(r->entries.size()) | r->code << 26 : 0xDC000000u);
  return b;
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  for (int probe : {58, 59, 60}) {
    const std::string P = std::to_string(probe);
    std::ifstream f(std::string(priv) + "/probe" + P + "/edit" + P + "_ret.bin", std::ios::binary);
    const std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
    if (e.empty()) { std::printf("probe %d missing: skipped\n", probe); if (probe == 60) continue; return 77; }
    const ml::World w = platform::load_ml_world(e);
    std::vector<int> regs;
    for (const auto& [id, n] : w.regs) regs.push_back(id);
    const auto R = ml::fixture_records(w, t.competitions, regs);
    size_t same = 0, first_bad = SIZE_MAX;
    for (size_t k = 0; k < 2000; ++k) {
      const auto img = image(k < R.records.size() ? &R.records[k] : nullptr);
      const bool eq = std::memcmp(img.data(), e.data() + 0xD65F64 + 0x208 * k, 0x208) == 0;
      same += eq;
      if (!eq && first_bad == SIZE_MAX) first_bad = k;
    }
    std::printf("probe %d: %zu records derived; %zu of 2000 equal byte for byte", probe, R.records.size(), same);
    if (first_bad != SIZE_MAX) std::printf(" (first difference: record %zu)", first_bad);
    std::printf("\n");
    CHECK(same == 2000);
    // +0x88: each regulation's round index list, 0xFFFFFFFF after it (0x3A entries)
    size_t lists_same = 0, lists = 0;
    for (uint32_t i = 0, n = u32(e, 0xD0BCF4); i < n; ++i) {
      const size_t o = 0xC12E9C + size_t(i) * 0x314;
      const int id = int16_t(e[o] | e[o + 1] << 8);
      const auto it = R.round_index.find(id);
      bool eq = true;
      for (size_t k = 0; k < 0x3A; ++k) {
        const uint32_t want = it != R.round_index.end() && k < it->second.size() ? it->second[k] : 0xFFFFFFFFu;
        eq &= u32(e, o + 0x88 + 4 * k) == want;
      }
      ++lists;
      lists_same += eq;
      if (!eq) std::printf("  reg %d: +0x88 list differs\n", id);
    }
    std::printf("  +0x88 lists equal %zu of %zu\n", lists_same, lists);
    CHECK(lists_same == lists);
  }
  std::printf(fails ? "FAILED\n" : "fixture_records ok\n");
  return fails ? 1 : 0;
}
