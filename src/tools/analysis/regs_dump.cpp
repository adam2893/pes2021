// Dumps CompetitionRegulation ids from every CPK in a dir. Local scratch tool.
#include <cstdio>
#include "formats/pesdb/pesdb.h"
#include "vfs/vfs.h"
int main(int argc, char** argv) {
  pes::vfs::Vfs v; v.mount_dir(argv[1]);
  auto b = v.read(argv[2]);
  for (auto& r : pes::pesdb::parse_regulations(b.data(), b.size())) std::printf("%u\t%u\t%u\t%u\t%s\t%s\n", r.id, r.parent, r.comp_id, r.teams, r.code.c_str(), r.name_en.c_str());
}
