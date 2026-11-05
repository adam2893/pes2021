// Extracts pesdb tables (as stored, still wrapped) through Vfs::mount_game into an out dir. Local scratch tool.
#include <cstdio>
#include <fstream>
#include "vfs/vfs.h"
int main(int argc, char** argv) {
  pes::vfs::Vfs v; v.mount_game(argv[1]);
  for (const char* t : {"Player", "Team", "Competition", "CompetitionEntry", "CompetitionKind", "CompetitionRegulation"}) {
    const std::string p = std::string("common/etc/pesdb/") + t + ".bin";
    auto b = v.read(p);
    std::ofstream(std::string(argv[2]) + "/" + t + ".bin", std::ios::binary).write(reinterpret_cast<const char*>(b.data()), b.size());
    std::printf("%s %zu bytes from %s\n", t, b.size(), v.source(p).c_str());
  }
}
