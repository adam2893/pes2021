// usage: team_raw <Data dir> <out.bin> -> writes the decoded Team.bin records (raw, 1532 bytes each) in file order
#include <cstdio>
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"
int main(int, char** v) {
  pes::vfs::Vfs f;
  f.mount_game(v[1]);
  const auto b = f.read("common/etc/pesdb/Team.bin");
  const auto ts = pes::pesdb::parse_teams(b.data(), b.size());
  FILE* o = std::fopen(v[2], "wb");
  for (const auto& t : ts) std::fwrite(t.raw.data(), 1, t.raw.size(), o);
  std::fclose(o);
  std::printf("%zu records\n", ts.size());
}
