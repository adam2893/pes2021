// The page of the passing days (PES_DATA): how long it runs, and that a picture of it depends on the time alone. The lengths are those of the films of the
// original (30 December 2026): 11 in, 60 at rest, 19 a day (9 from 14 days on), 10 to turn the sheet, 60 and 29 for a late icon, 60 at rest, 8 out.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "screens/calendar_view.h"
#include "vfs/vfs.h"

using namespace pes;

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("skip: PES_DATA not set\n"); return 77; }
  int bad = 0;
  try {
    vfs::Vfs files;
    files.mount_game(data);
    ui::Library lib([&](const std::string& p) { return files.read(p); }, "use");
    struct { size_t passed; bool late; uint32_t pictures; } const cases[] = {
        {1, false, 11 + 60 + 19 + 60 + 8}, {2, false, 11 + 60 + 2 * 19 + 60 + 8}, {5, true, 11 + 60 + 5 * 19 + 60 + 29 + 60 + 8},
        {12, false, 11 + 60 + 12 * 19 + 10 + 60 + 8}, {15, true, 11 + 60 + 15 * 9 + 10 + 60 + 29 + 60 + 8}};
    for (const auto& c : cases) {
      screens::CalendarContent content;
      content.passed = c.passed;
      content.last_comes_late = c.late;
      for (int d = 0; d < 48; ++d) content.days.push_back({.day = d % 31 + 1});
      screens::CalendarView step(lib, content, 100), jump(lib, content, 100);
      uint32_t now = 100;
      for (; !step.over() && now < 2000; ++now) step.go(now);
      --now;   // the picture at which it was over
      if (now - 100 != c.pictures) { std::printf("FAIL %zu days: %u pictures, %u expected\n", c.passed, now - 100, c.pictures); ++bad; }
      const auto last = jump.draw(now - 9);   // the last one at rest, with nothing drawn before it
      if (last.empty() || !jump.draw(now).empty()) { std::printf("FAIL %zu days: its end is not drawn\n", c.passed); ++bad; }
    }
  } catch (const std::exception& e) { std::printf("FAIL %s\n", e.what()); return 1; }
  std::printf(bad ? "FAILED\n" : "calendar view ok\n");
  return bad ? 1 : 0;
}
