// K5a: the regulation table built from the installed files (ml::build_regulation_table) against the table the game built at load
// (probe 54, Competition_MLSetup_Run entry: EditData +0xC12E9C, 0x314-byte records, count +0xD0BCF4). The dump is the expected result
// only. Asserted: the same ids in the same order, and every built field equal on every record (per-field mismatch counts are printed).
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe54/edit54_run.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.size() < 0xD0BCF8) { std::printf("probe 54 dump missing: skipped\n"); return 77; }
  auto u16 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8); };
  auto u32 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8 | e[o + 2] << 16 | uint32_t(e[o + 3]) << 24); };
  auto s16 = [&](size_t o) { return int(int16_t(u16(o))); };
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  auto rd = [&](const char* n) { return v.read(std::string("common/etc/pesdb/") + n); };
  const auto rb = rd("CompetitionRegulation.bin"), cb = rd("Competition.bin"), kb = rd("CompetitionKind.bin"), eb = rd("CompetitionEntry.bin");
  const auto rules = platform::read_regulation_rules(exe, v);
  CHECK(rules.child_type.size() == 11);
  CHECK(rules.owner_word == 0x16);  // BallCondition.bin row 25 (ball 22, condition 0x1A); the +0x50 word in every dump, probe 61 included
  const auto t = ml::build_regulation_table(pesdb::parse_regulations(rb.data(), rb.size()), pesdb::parse_competitions(cb.data(), cb.size()),
                                            pesdb::parse_kinds(kb.data(), kb.size()), pesdb::parse_entries(eb.data(), eb.size()), rules);
  const size_t n = u32(0xD0BCF4);
  std::printf("regulation table: game %zu records, ours %zu\n", n, t.size());
  CHECK(n == t.size());
  // T7-A8-1: the knockout targets ProgressionSwitch reads from the group regulations' +0x78 on vanilla data.
  for (const auto& [grp, ko] : {std::pair<int, int>{3, 4}, {9, 10}, {15, 16}, {34, 35}})
    for (const auto& g : t) if (g.id == grp) CHECK(g.next == ko);
  std::map<std::string, int> bad;
  std::map<std::string, std::vector<std::string>> eg;  // first mismatches per field
  auto cmp = [&](const char* name, int id, uint64_t game, uint64_t ours) {
    if (game == ours) return;
    ++bad[name];
    if (eg[name].size() < 3) {
      char b[96];
      std::snprintf(b, sizeof b, "reg %d game %#llx ours %#llx", id, (unsigned long long)game, (unsigned long long)ours);
      eg[name].push_back(b);
    }
  };
  for (size_t i = 0; i < std::min(n, t.size()); ++i) {
    const size_t o = 0xC12E9C + i * 0x314;
    const auto& g = t[i];
    const int id = int(u16(o));
    cmp("id", id, u16(o), uint32_t(g.id));
    cmp("comp +0x80", id, u32(o + 0x80), uint32_t(g.comp));
    cmp("parent +0x76", id, uint32_t(s16(o + 0x76)), uint32_t(g.parent));
    cmp("next +0x78", id, uint32_t(s16(o + 0x78)), uint32_t(g.next));
    cmp("prev +0x7A", id, uint32_t(s16(o + 0x7A)), uint32_t(g.prev));
    cmp("link +0x7C", id, uint32_t(s16(o + 0x7C)), uint32_t(g.link));
    cmp("below +0x7E", id, uint32_t(s16(o + 0x7E)), uint32_t(g.below));
    cmp("kind +0x84", id, u32(o + 0x84), uint32_t(g.kind));
    cmp("+0x230", id, u32(o + 0x230), g.w230);
    cmp("+0x2F4", id, u32(o + 0x2F4), g.w2f4);
    cmp("+0x2F8", id, u32(o + 0x2F8), g.w2f8);
    for (int b = 0; b < 32; ++b) {  // the packed words bit by bit, so a mismatch names its field
      static const char* w[4] = {"w300", "w304", "w308", "w30c"};
      const uint32_t ours[4] = {g.w300, g.w304, g.w308, g.w30c};
      for (int k = 0; k < 4; ++k) {
        const std::string nm = std::string(w[k]) + " bit " + std::to_string(b);
        cmp(nm.c_str(), id, u32(o + 0x300 + 4 * size_t(k)) >> b & 1, ours[k] >> b & 1);
      }
    }
    bool same = g.teams.size() == (e[o + 0x30A] & 0x7Fu);
    for (size_t k = 0; same && k < g.teams.size(); ++k) same = u32(o + 0x170 + 4 * k) == g.teams[k];
    cmp("teams", id, same ? 0 : 1, 0);
  }
  for (const auto& [k, c] : bad) {
    std::printf("  %-14s %3d records differ:", k.c_str(), c);
    for (const auto& x : eg[k]) std::printf("  %s;", x.c_str());
    std::printf("\n");
  }
  CHECK(bad.empty());
  std::printf(fails ? "FAILED\n" : "regulation_table ok\n");
  return fails ? 1 : 0;
}
