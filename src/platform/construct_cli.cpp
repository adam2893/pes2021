#include "construct_cli.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

namespace pes::platform {

int run_construct(const std::string& data_dir, const std::string& base_dump, uint32_t club, uint64_t seed) {
  std::ifstream f(base_dump, std::ios::binary);
  const std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty()) {
    std::fprintf(stderr, "construct: cannot read %s\n", base_dump.c_str());
    return 2;
  }
  const pes::ml::World base = load_ml_world(e);
  pes::vfs::Vfs v;
  v.mount_game(data_dir);
  const auto c = construct_world(v, data_dir + "/../PES2021.exe", club, seed, base);
  std::printf("HYBRID WORLD: constructor stages K1-K5a plus dump-sourced groups from %s; not a native career\n", base_dump.c_str());
  std::printf("%s", provenance_report(c, pes::ml::compare_worlds(base, c.world, c.stand_ins())).c_str());
  std::printf("construct: %s\n", c.ok() ? "valid" : "INVALID");
  return c.ok() ? 0 : 1;
}

}  // namespace pes::platform
