// The pages a career is begun with, on the game before a career (world_before_career). Expected: the original's own pages of 31 December 2026 (club choice of
// "New", Jupiler Pro League, Anderlecht): the order of the leagues, the three strengths and the stars, the squad in the order it is listed.
// Needs PES_DATA (77 without it).
#include <unistd.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "career_session.h"
#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/player_search.h"
#include "pc/construct_world.h"

using namespace pes;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: skipped\n"); return 77; }
  const auto saves = std::filesystem::temp_directory_path() / ("pes_career_start_" + std::to_string(::getpid()));
  platform::CareerSession s(data, saves.string(), "eng");
  const ml::World w = platform::world_before_career(s.vfs, s.exe);
  auto groups = ml::view::club_groups(w, s.tables);
  const auto info = [&](size_t group) {
    const auto i = ml::view::league_info(w, groups[group].regulation);
    std::vector<std::string> out;
    for (const int cup : i.cups) out.push_back(s.names.whole_competition(cup));
    out.push_back(i.upper < 0 ? "-" : s.names.whole_competition(i.upper) + " / " + s.names.whole_competition(i.lower));
    return out;
  };
  std::vector<std::string> leagues;
  CHECK(groups.size() == 30);   // with the four parts of the world whose clubs play in no league here
  for (const auto& g : groups) leagues.push_back(g.regulation < 0 ? "-" : s.names.whole_competition(g.regulation));
  for (const auto& l : leagues) std::printf("%s | ", l.c_str());
  std::printf("\n");
  CHECK(leagues.size() > 4 && leagues[0] == "Jupiler Pro League" && leagues[1] == "3F Superliga" && leagues[2] == "English League" && leagues[3] == "English 2nd Division");
  CHECK(!groups.empty() && groups[0].clubs[0] != 0);
  using List = std::vector<std::string>;
  const List england = {"Club International Cup", "European Club Championship", "European Masters Cup", "European Super Cup", "England Cup", "English Super Cup",
                        "English League / English 2nd Division"};
  CHECK((info(0) == List{"Club International Cup", "European Club Championship", "European Masters Cup", "European Super Cup", "Belgian Cup", "Belgian Super Cup", "-"}));
  CHECK(info(2) == england);
  CHECK(info(3) == england);   // the lower division tells the same
  for (const auto& g : groups)
    if (g.regulation < 0) {
      std::printf("%s to:", s.names.team(g.clubs[0]).c_str());
      for (const int l : ml::view::leagues_to_join(w, g.clubs[0])) std::printf(" %d %s,", l, s.names.whole_competition(l).c_str());
      std::printf("\n");
    }
  // Seen on the original's page for AEK Athens, as far as the Swiss league; the two after it follow from the same rule.
  for (const auto& g : groups)
    if (s.names.team(g.clubs[0]) == "AEK ATHENS") CHECK((ml::view::leagues_to_join(w, g.clubs[0]) == std::vector<int>{115, 141, 17, 20, 18, 21, 22, 116, 133, 19, 117, 118, 50}));
  CHECK(ml::view::leagues_to_join(w, groups[0].clubs[0]).empty());
  if (!groups.empty() && !groups[0].clubs.empty()) {
    const uint32_t club = groups[0].clubs[0];
    const auto v = ml::view::strength_view(w, s.tables.development, club);
    std::printf("%s %d %d %d %.1f\n", s.names.team(club).c_str(), v.forwards, v.midfield, v.defence, double(v.stars));
    CHECK(v.forwards == 75 && v.midfield == 72 && v.defence == 73 && v.stars == 3.5f);
    const auto squad = ml::view::listed_squad(w, club);
    std::vector<std::string> names;
    for (const uint32_t p : squad) names.push_back(s.names.listed_player(w, p));
    for (const auto& n : names) std::printf("%s, ", n.c_str());
    std::printf("(%zu)\n", names.size());
    const std::vector<std::string> first = {"VAN CROMBRUGGE", "D. LUCKASSEN", "V. KOMPANY", "M. MURILLO", "E. COBBAUT"};
    CHECK(names.size() == 34);   // 32 are listed, "2 Others"
    for (size_t i = 0; i < first.size() && i < names.size(); ++i) CHECK(names[i] == first[i]);
  }
  std::filesystem::remove_all(saves);
  std::printf("%s\n", fails ? "failed" : "ok");
  return fails != 0;
}
