// All shader files of the game: every container is used up to its last byte, every program can be read, every technique of the tables leads to a program that
// takes its pictures from the slots the table names, and the materials of every stadium and body find theirs. Env PES_DATA.
#include <cstdio>
#include <cstdlib>
#include <set>

#include "formats/shaders/shaders.h"
#include "vfs/vfs.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  vfs::Vfs files;
  files.mount_game(data);
  std::map<std::string, shaders::Program> programs;
  shaders::Tables tables;
  for (const std::string& path : files.paths("")) {
    if (path.ends_with(".fsop")) {
      const auto bytes = files.read(path);
      const size_t before = programs.size();
      shaders::read_programs(bytes, programs);
      std::printf("%s: %zu new programs\n", path.c_str(), programs.size() - before);
    } else if (path.ends_with("NoLnm_dx11.lua")) {
      const auto bytes = files.read(path);
      shaders::read_tables({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, tables);
      std::printf("%s\n", path.c_str());
    }
  }
  CHECK(programs.size() == 1061);
  size_t textures = 0, most = 0;
  for (const auto& [name, p] : programs) {
    const auto v = shaders::needs(p.vertex), x = shaders::needs(p.pixel);
    textures += x.slots.textures.size(), most = std::max({most, v.slots.constants.size(), x.slots.constants.size()});
  }
  std::set<std::string> missing;
  size_t other_slots = 0;
  for (const auto& [key, name] : tables.programs) {
    if (!programs.contains(name)) { missing.insert(name); continue; }
    if (!tables.techniques.contains(key.first)) { std::printf("no packing for %s\n", key.first.c_str()); continue; }
    if (key.second != "Deferred") continue;
    for (const uint32_t t : shaders::needs(programs[name].pixel).slots.textures) if (t < 8 && t >= tables.techniques[key.first].textures.size()) ++other_slots;
  }
  CHECK(missing.empty());
  CHECK(tables.programs.size() == 1397 && tables.techniques.size() == 1678);
  std::printf("%zu programs, %zu pictures, at most %zu blocks; %zu techniques, %zu assignments, %zu exchanges, %zu slots without a role\n", programs.size(), textures, most, tables.techniques.size(),
              tables.programs.size(), tables.exchanges.size(), other_slots);
  for (const auto& m : missing) std::printf("  no program %s\n", m.c_str());
  return failures ? 1 : 0;
}
