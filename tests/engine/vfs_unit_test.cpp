// VFS unit test: two tiny synthetic CPKs built with the CPK test builder (no game data).
#include <cstdio>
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
  if (vfs_failures == 0) std::printf("vfs unit: ok\n");
  return vfs_failures ? 1 : 0;
}
