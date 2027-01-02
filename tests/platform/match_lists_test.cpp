// The grounds and the balls of a match outside a career, from the installed files, against what the pages of the original show (lab, FINDINGS 2027-01-02):
// with "Random" and the home club's ground 50 stadiums, with "Random" 42 balls of which MOMENTO is the 24th. Needs PES_DATA (77 otherwise).
#include <cstdio>
#include <cstdlib>

#include "pc/career_files.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: skipped\n"); return 77; }
  vfs::Vfs v;
  v.mount_game(data);
  const auto grounds = platform::friendly_grounds(v);
  const auto balls = platform::friendly_balls(v);
  CHECK(grounds.size() == 48 && balls.size() == 41);
  if (grounds.size() == 48) {
    CHECK(grounds[0].name == "Camp Nou");
    CHECK(grounds[46].id == 60 && grounds[47].id == menu::kFixedGrassGround);
    for (const auto& g : grounds) CHECK(!g.name.empty() && !(g.roofed && g.snow));
  }
  if (balls.size() == 41) CHECK(balls[23].id == 22 && balls[23].name.find("MOMENTO") != std::string::npos);
  const auto strips = platform::team_strips(v);
  CHECK(strips.size() == 740);
  if (const auto t = strips.find(174); t != strips.end()) CHECK(t->second.size() == 2 && (t->second[0].first == menu::Strip::Rgb{0x35, 0x2D, 0x61}));   // Anderlecht
  else CHECK(!"Anderlecht's strips");
  // Those of the European championship, in the order of its page.
  const auto european = platform::friendly_grounds(v, true);
  const char* const names[] = {"Fußball Arena München", "Wembley Stadium", "Stadio Olimpico", "Saint Petersburg stadium", "Johan Cruijff ArenA", "eFootball Stadium"};
  CHECK(european.size() == 6);
  for (size_t i = 0; i < european.size() && i < 6; ++i) CHECK(european[i].name == names[i]);
  const auto ball = platform::friendly_balls(v, true);
  CHECK(ball.size() == 1 && ball[0].name.find("UNIFORIA") != std::string::npos);
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
