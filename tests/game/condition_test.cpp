#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "team/condition.h"

using namespace pes::team;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void replay(const char* name, size_t want_players) {
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/" + name);
  CHECK(f.good());
  pes::competition::Xorshift128 rng;
  std::vector<ConditionInput> roster;
  std::vector<int> expect;
  size_t players = 0, bad = 0;
  bool have_team = false, final_ok = false;
  auto flush = [&] {
    if (!have_team) return;
    auto got = update_team_condition(roster, rng);
    for (size_t i = 0; i < got.size(); ++i) bad += got[i] != expect[i];
    players += got.size();
    roster.clear(); expect.clear();
  };
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    if (tag == "S") { for (auto& w : rng.s) is >> std::hex >> w; }
    else if (tag == "T") { flush(); have_team = true; }
    else if (tag == "P") { int s, a, e; is >> s >> a >> e; roster.push_back({s, a}); expect.push_back(e); }
    else if (tag == "E") {
      flush(); have_team = false;
      std::array<uint32_t, 4> e{};
      for (auto& w : e) is >> std::hex >> w;
      final_ok = e == rng.s;
    }
  }
  std::printf("%s: %zu players, %zu mismatches, state %s\n", name, players, bad, final_ok ? "ok" : "BAD");
  CHECK(players == want_players);
  CHECK(bad == 0);
  CHECK(final_ok);
}

int main() {
  replay("condition_run38.txt", 2408);
  replay("condition_run39.txt", 2413);
  CHECK(recover_stamina(70, 84, 3) == 88);
  CHECK(recover_stamina(57, 58, 3) == 72);
  CHECK(recover_stamina(20, 60, 1) == 35);
  CHECK(recover_stamina(99, 90, 2) == 100);
  CHECK(post_match_stamina(100, 90, false) == 73);
  CHECK(post_match_stamina(100, 90, true) == 76);
  CHECK(post_match_stamina(10, 90, false) == 0);
  return fails ? 1 : 0;
}
