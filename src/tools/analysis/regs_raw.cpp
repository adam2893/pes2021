// Writes every CompetitionRegulation record raw (2352 bytes each) to stdout. Local scratch tool.
#include <cstdio>
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"
int main(int argc, char** argv) {
  pes::vfs::Vfs v; v.mount_dir(argv[1]);
  auto b = v.read(argv[2]);
  for (auto& r : pes::pesdb::parse_regulations(b.data(), b.size())) fwrite(r.raw.data(), 1, r.raw.size(), stdout);
}
