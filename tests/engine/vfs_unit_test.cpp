// VFS unit test: two tiny synthetic CPKs built with the CPK test builder (no game data).
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <tuple>

#include "vfs/vfs.h"

#define main cpk_unit_main
#include "cpk_unit_test.cpp"
#undef main

static int vfs_failures = 0;
#define VCHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++vfs_failures; } } while (0)

int main() {
  const Bytes a1 = {1, 1, 1}, a2 = {2, 2}, b1 = {9, 9, 9, 9};
  pes::vfs::Vfs v;
  v.mount("a.cpk", open_bytes(build_cpk({{"d", "one.bin", a1, a1.size()}, {"d\\e", "two.bin", a2, a2.size()}}, true)));
  VCHECK(v.file_count() == 2 && v.duplicate_count() == 0);
  v.mount("b.cpk", open_bytes(build_cpk({{"d", "one.bin", b1, b1.size()}}, true)));
  VCHECK(v.archive_count() == 2 && v.file_count() == 2 && v.duplicate_count() == 1);
  VCHECK(v.read("d/one.bin") == b1);          // later mount wins
  VCHECK(v.source("d/one.bin") == "b.cpk");
  VCHECK(v.read("d/e/two.bin") == a2);        // untouched path still from first archive
  VCHECK(v.source("d/e/two.bin") == "a.cpk");
  VCHECK(v.exists("d/one.bin") && !v.exists("d/nope.bin") && v.source("x") == "");
  bool threw = false;
  try { v.read("d/nope.bin"); } catch (const pes::cpk::Error&) { threw = true; }
  VCHECK(threw);
  // A part of a file, of an archive's entry and of one in a folder of a mod; past the end it is refused.
  {
    namespace fs = std::filesystem;
    const fs::path mod = fs::temp_directory_path() / "pes_vfs_part_test";
    fs::create_directories(mod);
    std::ofstream(mod / "long.bin", std::ios::binary) << "0123456789";
    v.begin_mods();
    v.mount_files("mod", mod.string(), {"long.bin"});
    VCHECK(v.size("long.bin") == 10 && v.read_part("long.bin", 3, 4) == (Bytes{'3', '4', '5', '6'}) && v.read_part("long.bin", 10, 0).empty());
    VCHECK(v.size("d/e/two.bin") == 2 && v.read_part("d/e/two.bin", 1, 1) == Bytes{2});
    for (const auto& [path, from, size] : {std::tuple{"long.bin", 8u, 3u}, {"long.bin", 11u, 0u}, {"d/e/two.bin", 1u, 2u}, {"none", 0u, 0u}}) {
      bool refused = false;
      try { v.read_part(path, from, size); } catch (const pes::cpk::Error&) { refused = true; }
      VCHECK(refused);
    }
    fs::remove_all(mod);
  }
  // regression: a missing directory is recorded, not thrown
  {
    pes::vfs::Vfs m;
    size_t n = 99;
    bool escaped = false;
    try { n = m.mount_dir("/nonexistent/pes_vfs_test_dir"); } catch (...) { escaped = true; }
    VCHECK(!escaped && n == 0 && m.failed().size() == 1);
  }
  // mount_game: Data/ first, then ../download on top (update pack wins). Throwaway files, removed here.
  {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "pes_vfs_mount_game_test";
    fs::remove_all(root);
    fs::create_directories(root / "Data");
    fs::create_directories(root / "download");
    auto write = [](const fs::path& p, const Bytes& b) { std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), b.size()); };
    write(root / "Data" / "dt10.cpk", build_cpk({{"d", "one.bin", a1, a1.size()}, {"d", "two.bin", a2, a2.size()}}, true));
    write(root / "download" / "dt80.cpk", build_cpk({{"d", "one.bin", b1, b1.size()}}, true));
    pes::vfs::Vfs g;
    VCHECK(g.mount_game((root / "Data").string()) == 2);
    VCHECK(g.read("d/one.bin") == b1 && g.source("d/one.bin") == "dt80.cpk");
    VCHECK(g.read("d/two.bin") == a2);
    pes::vfs::Vfs only;  // no download folder: Data alone, no failure recorded
    fs::remove_all(root / "download");
    VCHECK(only.mount_game((root / "Data").string()) == 1 && only.failed().empty() && only.read("d/one.bin") == a1);
    fs::remove_all(root);
  }
  if (vfs_failures == 0) std::printf("vfs unit: ok\n");
  return vfs_failures ? 1 : 0;
}
