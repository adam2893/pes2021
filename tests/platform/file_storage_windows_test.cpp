// src/platform/file_storage.h on Windows; the counterpart of file_storage_test.cpp, whose means are POSIX. Acceptance criteria, written first:
//  1. write, read, names, remove; an absent file is none. A name with letters outside ASCII comes back as it was given.
//  2. A write the system refuses (another program holds the file) throws; the old content stays.
//  3. A process ended at any moment of writing over the same file leaves a whole file, the old one or a new one: 60 processes, ended after
//     0 to 30 ms, each writing 3 MB contents again and again.
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <stdexcept>

#include "file_storage.h"

using Bytes = std::vector<uint8_t>;
namespace fs = std::filesystem;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main(int argc, char** argv) {
  if (argc == 2) {  // the process that gets ended
    pes::platform::FileStorage s(argv[1]);
    for (uint8_t n = 0;; ++n) s.write("x.sav", Bytes(3'000'000, n));
  }
  const fs::path folder = fs::temp_directory_path() / ("pes_file_storage_" + std::to_string(GetCurrentProcessId()));
  pes::platform::FileStorage s(folder.string());
  // 1.
  CHECK(s.names().empty() && !s.read("x.sav"));
  s.write("x.sav", {1, 2, 3});
  s.write("x.sav", {4});
  s.write("b.sav", {});
  CHECK(s.names() == std::vector<std::string>({"b.sav", "x.sav"}) && s.read("x.sav") == Bytes({4}) && s.read("b.sav") == Bytes());
  s.remove("b.sav");
  s.remove("b.sav");
  const std::string other = "\xD0\xA1\xC3\xA9\xE6\x97\xA5.sav";
  s.write(other, {7});
  CHECK(s.read(other) == Bytes({7}) && fs::exists(folder / L"\u0421\u00E9\u65E5.sav"));
  s.remove(other);
  CHECK(s.names().size() == 1);
  // 2.
  const HANDLE held = CreateFileW((folder / "x.sav").c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  CHECK(held != INVALID_HANDLE_VALUE);
  bool refused = false;
  try { s.write("x.sav", {5}); } catch (const std::runtime_error&) { refused = true; }
  CloseHandle(held);
  CHECK(refused && s.read("x.sav") == Bytes({4}));
  // 3.
  int seen = 0;
  for (DWORD i = 0; i < 60; ++i) {
    std::wstring line = L"\"" + fs::path(argv[0]).wstring() + L"\" \"" + folder.wstring() + L"\"";
    STARTUPINFOW start{};
    start.cb = sizeof start;
    PROCESS_INFORMATION child{};
    CHECK(CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &start, &child));
    for (int wait = 0; i == 0 && wait < 500 && s.read("x.sav")->size() < 10; ++wait) Sleep(10);  // the first one may take its time to start
    Sleep(20 + i / 2);
    TerminateProcess(child.hProcess, 1);
    WaitForSingleObject(child.hProcess, INFINITE);
    CloseHandle(child.hThread);
    CloseHandle(child.hProcess);
    const Bytes left = s.read("x.sav").value_or(Bytes());
    CHECK(left.size() == 3'000'000 && std::ranges::all_of(left, [&](uint8_t b) { return b == left[0]; }));
    seen += fs::exists(folder / "x.sav.tmp");
  }
  fs::remove_all(folder);
  std::printf("file storage on Windows: %d failures; %d of 60 were ended in the middle of a write\n", fails, seen);
  return fails != 0;
}
