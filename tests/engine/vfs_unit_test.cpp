// VFS unit test: two tiny synthetic CPKs built with the CPK test builder (no game data).
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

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
  // An archive inside an archive: its files take the rank of the source it lies in, whenever it is mounted.
  {
    namespace fs = std::filesystem;
    const fs::path root = fs::temp_directory_path() / "pes_vfs_inside_test";
    fs::remove_all(root);
    fs::create_directories(root / "Data");
    fs::create_directories(root / "mod" / "bg");
    auto write = [](const fs::path& p, const Bytes& b) { std::ofstream(p, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size())); };
    const Bytes inner = build_cpk({{"bg\\st", "pitch", a1, a1.size()}, {"bg\\st", "sky", a2, a2.size()}}, true), moved = build_cpk({{"bg\\st", "pitch", b1, b1.size()}}, true);
    write(root / "Data" / "dt30.cpk", build_cpk({{"bg", "st.cpk", inner, inner.size()}, {"d", "one.bin", a1, a1.size()}}, true));
    write(root / "Data" / "dt31.cpk", build_cpk({{"bg\\st", "sky", b1, b1.size()}}, true));
    write(root / "mod" / "bg" / "st.cpk", moved);
    pes::vfs::Vfs g;
    g.mount_dir((root / "Data").string());
    VCHECK(!g.exists("bg/st/pitch"));
    g.mount_inside("bg/st.cpk");
    g.mount_inside("bg/st.cpk");
    VCHECK(g.archive_count() == 3 && g.read("bg/st/pitch") == a1 && g.source("bg/st/pitch") == "bg/st.cpk");
    VCHECK(g.read("bg/st/sky") == b1);          // the later archive of the game stays above
    bool refused = false;
    try { g.mount_inside("bg/none.cpk"); } catch (const pes::cpk::Error&) { refused = true; }
    VCHECK(refused);
    pes::vfs::Vfs loose;                         // a mod's single file above the game's archive that is mounted after it
    loose.mount_dir((root / "Data").string());
    loose.begin_mods();
    fs::create_directories(root / "mod" / "BG" / "st");
    write(root / "mod" / "BG" / "st" / "Pitch", b1);
    loose.mount_files("loose", (root / "mod").string(), {"BG/st/Pitch"});
    loose.mount_inside("bg/st.cpk");
    VCHECK(loose.read("bg/st/pitch") == b1 && loose.from_mod("bg/st/pitch") && loose.read_game("bg/st/pitch") == a1);
    VCHECK(loose.read("bg/st/sky") == b1 && !loose.from_mod("bg/st/sky"));
    pes::vfs::Vfs whole;                         // a mod's archive in place of the game's
    whole.mount_dir((root / "Data").string());
    whole.begin_mods();
    whole.mount_files("whole", (root / "mod").string(), {"bg/st.cpk"});
    whole.mount_inside("bg/st.cpk");
    VCHECK(whole.read("bg/st/pitch") == b1 && whole.from_mod("bg/st/pitch") && !whole.from_mod("bg/st/sky"));
    fs::remove_all(root);
  }
  if (vfs_failures == 0) std::printf("vfs unit: ok\n");
  return vfs_failures ? 1 : 0;
}
