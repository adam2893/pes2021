// K5a: the entry table built from the installed files (platform::career_team_files, ml::build_entry_table) against the table the game
// built at load (probe 54, Competition_MLSetup_Run entry: EditData +0xD0BD04, 123 key lists, counts at +0x5A168 + 2k). The dump is the
// expected result only. Asserted: 123 of 123 lists equal in order. Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "pc/career_files.h"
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
  if (e.size() < 0xD0BD04 + 0x5A168 + 2 * 0x7B) { std::printf("probe 54 dump missing: skipped\n"); return 77; }
  auto u16 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8); };
  auto u32 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8 | e[o + 2] << 16 | uint32_t(e[o + 3]) << 24); };
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const auto tf = platform::career_team_files(v, exe, platform::career_clubs(v, exe));
  int equal = 0, nonempty = 0;
  for (int k = 0; k < 0x7B; ++k) {
    std::vector<uint32_t> ref;
    const size_t n = std::min<size_t>(u16(0xD0BD04 + 0x5A168 + 2 * size_t(k)), 0x2EE);
    for (size_t i = 0; i < n; ++i) ref.push_back(u32(0xD0BD04 + (size_t(k) * 0x2EE + i) * 4));
    const auto it = tf.key_teams.find(k);
    const auto got = it == tf.key_teams.end() ? std::vector<uint32_t>{} : it->second;
    nonempty += !ref.empty();
    if (ref == got) ++equal;
    else std::printf("  key %d differs: game %zu teams, ours %zu\n", k, ref.size(), got.size());
  }
  std::printf("entry table: %d of 123 key lists equal in order (%d hold teams)\n", equal, nonempty);
  CHECK(equal == 0x7B);
  std::printf(fails ? "FAILED\n" : "entry_table ok\n");
  return fails ? 1 : 0;
}
