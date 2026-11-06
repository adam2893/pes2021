// usage: team_list <Data dir> -> "file_index id country name" for every Team.bin record, read-only
#include <cstdio>
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"
int main(int, char** v) {
  pes::vfs::Vfs f;
  f.mount_game(v[1]);
  const auto b = f.read("common/etc/pesdb/Team.bin");
  const auto ts = pes::pesdb::parse_teams(b.data(), b.size());
  for (size_t i = 0; i < ts.size(); ++i) std::printf("%zu %u %x %s\n", i, ts[i].id, ts[i].country, ts[i].name.c_str());
}
