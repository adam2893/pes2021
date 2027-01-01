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
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails != 0;
}
