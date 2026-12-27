// K5a: the venue tables built from the installed Stadium.bin and StadiumWeight.bin (ml::build_venue_table) against the tables the game
// built at load (probe 54: stadium records at EditData +0x18378A0, 200 bytes, id at +4, count +0x183AB68; pairs at +0x183B0F8, 8 bytes,
// count +0x183C098). The dump is the expected result only. Asserted: the stadium ids and every pair (stadium, kind, weight and the
// 10-bit field at bits 16-25) equal in order. Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "ml/venue_table.h"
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
  if (e.size() < 0x183C09C) { std::printf("probe 54 dump missing: skipped\n"); return 77; }
  auto u16 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8); };
  auto u32 = [&](size_t o) { return uint32_t(e[o] | e[o + 1] << 8 | e[o + 2] << 16 | uint32_t(e[o + 3]) << 24); };
  vfs::Vfs v;
  v.mount_game(data);
  const auto sb = v.read("common/etc/pesdb/Stadium.bin"), wb = v.read("common/etc/pesdb/StadiumWeight.bin");
  const auto su = pesdb::unwrap(sb.data(), sb.size()), wu = pesdb::unwrap(wb.data(), wb.size());
  const auto t = ml::build_venue_table(su, wu);
  const size_t ns = u32(0x183AB68), np = u32(0x183C098);
  std::printf("venue: game %zu stadiums, %zu pairs; ours %zu, %zu\n", ns, np, t.stadiums.size(), t.pairs.size());
  CHECK(ns == t.stadiums.size() && np == t.pairs.size());
  int sbad = 0, pbad = 0;
  for (size_t k = 0; k < std::min(ns, t.stadiums.size()); ++k) sbad += u16(0x18378A0 + 200 * k + 4) != t.stadiums[k];
  for (size_t k = 0; k < std::min(np, t.pairs.size()); ++k) {
    const size_t o = 0x183B0F8 + 8 * k, r = 8 * k;
    const auto& p = t.pairs[k];
    const bool ok = u16(o) == p.stadium && e[o + 4] == p.kind && int(u32(o + 4) >> 8 & 0x7F) == p.weight &&
                    (u32(o) >> 16 & 0x3FF) == uint32_t((wu[r + 2] | wu[r + 3] << 8) & 0x3FF);
    if (!ok && pbad < 3) std::printf("  pair %zu differs\n", k);
    pbad += !ok;
  }
  const auto seats = ml::ground_capacities(su);
  int cbad = 0;
  for (size_t k = 0; k < ns; ++k) cbad += !seats.count(int(u16(0x18378A0 + 200 * k + 4))) || (u32(0x18378A0 + 200 * k) & 0xFFFFF) != seats.at(int(u16(0x18378A0 + 200 * k + 4)));
  std::printf("stadiums differing %d, pairs differing %d, seats differing %d\n", sbad, pbad, cbad);
  CHECK(sbad == 0 && pbad == 0 && cbad == 0 && ns > 0);
  std::printf(fails ? "FAILED\n" : "venue_table ok\n");
  return fails ? 1 : 0;
}
