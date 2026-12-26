// src/platform/file_storage.h on a real folder. Acceptance criteria, written first:
//  1. write, read, names, remove; an absent file is none; an empty file is an empty file. Names with a folder in them, hidden names and ".tmp"
//     are refused, before anything is touched. ".tmp" leftovers are not listed and do not stop the next write.
//  2. A write the system refuses (file size limit, as on a full disk; folder without write permission) throws; the old content stays, nothing
//     is left behind.
//  3. A process killed at any moment of writing over the same file leaves a whole file, the old one or a new one: 60 processes, killed after
//     0 to 30 ms, each writing 3 MB contents again and again.
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>

#include "file_storage.h"

using Bytes = std::vector<uint8_t>;
namespace fs = std::filesystem;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
template <class F> static bool throws(F f) {
  try { f(); } catch (const std::runtime_error&) { return true; }
  return false;
}

int main() {
  const fs::path folder = fs::temp_directory_path() / ("pes_file_storage_" + std::to_string(::getpid()));
  pes::platform::FileStorage s((folder / "a" / "saves").string());
  const fs::path dir = folder / "a" / "saves";
  // 1.
  CHECK(s.names().empty() && !s.read("x.sav"));
  s.write("x.sav", {1, 2, 3});
  s.write("b.sav", {});
  s.write("x.sav", {4});
  std::ofstream(dir / "x.sav.tmp") << "an interrupted write, longer than the next one";
  CHECK(s.names() == std::vector<std::string>({"b.sav", "x.sav"}) && s.read("x.sav") == Bytes({4}) && s.read("b.sav") == Bytes());
  s.write("x.sav", {5, 6});
  CHECK(s.read("x.sav") == Bytes({5, 6}) && !fs::exists(dir / "x.sav.tmp"));
  s.remove("b.sav");
  s.remove("b.sav");
  CHECK(s.names().size() == 1);
  for (const char* n : {"", ".", "..", "../x.sav", "a/b", "a\\b", ".hidden", "x.tmp"})
    CHECK(throws([&] { s.write(n, {1}); }) && throws([&] { (void)s.read(n); }) && throws([&] { s.remove(n); }));
  CHECK(std::distance(fs::directory_iterator(dir), {}) == 1);
  // 2.
  {
    std::signal(SIGXFSZ, SIG_IGN);
    rlimit before{};
    ::getrlimit(RLIMIT_FSIZE, &before);
    const rlimit small{100000, before.rlim_max};
    ::setrlimit(RLIMIT_FSIZE, &small);
    CHECK(throws([&] { s.write("x.sav", Bytes(300000, 9)); }));
    ::setrlimit(RLIMIT_FSIZE, &before);
    CHECK(s.read("x.sav") == Bytes({5, 6}) && std::distance(fs::directory_iterator(dir), {}) == 1);
    ::chmod(dir.c_str(), 0500);
    CHECK(::geteuid() == 0 || throws([&] { s.write("x.sav", {7}); }));  // root writes anyway
    ::chmod(dir.c_str(), 0700);
    CHECK(::geteuid() == 0 || s.read("x.sav") == Bytes({5, 6}));
  }
  // 3.
  {
    constexpr size_t kSize = 3000000;
    s.write("k.sav", Bytes(kSize, 0));
    std::set<uint8_t> seen;
    int broken = 0, cut = 0;
    for (int i = 0; i < 60; ++i) {
      const pid_t child = ::fork();
      if (child == 0) {
        for (uint8_t v = uint8_t(i * 4);; ++v) s.write("k.sav", Bytes(kSize, v));
      }
      ::usleep(useconds_t(i * 500));
      ::kill(child, SIGKILL);
      ::waitpid(child, nullptr, 0);
      cut += fs::exists(dir / "k.sav.tmp");
      const auto b = s.read("k.sav");
      if (!b || b->size() != kSize || std::count(b->begin(), b->end(), (*b)[0]) != ptrdiff_t(kSize)) ++broken;
      else seen.insert((*b)[0]);
    }
    std::printf("killed writers: 60, stopped inside a write %d, different whole files seen %zu, broken %d\n", cut, seen.size(), broken);
    CHECK(broken == 0 && cut > 0 && seen.size() > 1);
  }
  fs::remove_all(folder);
  std::printf(fails ? "FAILED: %d\n" : "ok\n", fails);
  return fails != 0;
}
