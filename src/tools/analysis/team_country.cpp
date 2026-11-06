// usage: team_country <Data dir> <team id>... -> "id country" per team (Team.bin bit 562 w9), read-only
#include <cstdio>
#include <cstdlib>
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"
int main(int c, char** v) {
  pes::vfs::Vfs f;
  f.mount_game(v[1]);
  const auto b = f.read("common/etc/pesdb/Team.bin");
  const auto ts = pes::pesdb::parse_teams(b.data(), b.size());
  for (int i = 2; i < c; ++i)
    for (const auto& t : ts)
      if (t.id == uint32_t(std::atoi(v[i]))) std::printf("%u %x\n", t.id, t.country);
}
