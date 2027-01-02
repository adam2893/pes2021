// The page on which the controllers choose their side. Expected values are read from the original (FINDINGS 2027-01-02).
#include <cstdio>

#include "menu/side_choice.h"

using pes::menu::SideChoice;
using Place = SideChoice::Place;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  SideChoice s(0);
  CHECK(s.pad(0).connected && s.pad(0).place == Place::home && !s.pad(1).connected);
  CHECK(!s.move(0, -1) && s.move(0, 1) && s.pad(0).place == Place::away);   // the main one always plays
  CHECK(!s.move(1, 1) && !s.coach(1));
  s.connect(1, true);
  CHECK(s.pad(1).place == Place::middle && !s.coach(1));
  CHECK(s.move(1, 1) && s.pad(1).place == Place::away && !s.coach(1));      // no coach beside the main one
  CHECK(s.move(1, -1) && s.move(1, -1) && s.pad(1).place == Place::home && s.coach(1));
  CHECK(!s.move(1, 1));                                                     // a guest who coaches stays
  CHECK(!s.move(0, -1));                                                    // nobody joins a coach
  CHECK(s.coach(0) && s.coach(1) && s.move(0, -1) && !s.pad(0).coach);      // who moves coaches no longer
  s.connect(2, true);
  CHECK(s.move(2, -1) && !s.coach(2) && s.coach(0));
  s.connect(1, false);
  CHECK(!s.pad(1).connected && s.pad(1).place == Place::middle);
  s.user(0, -1);
  CHECK(s.pad(0).user == pes::menu::kPresets - 1);
  s.user(0, 1);
  CHECK(s.pad(0).user == 0);
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
