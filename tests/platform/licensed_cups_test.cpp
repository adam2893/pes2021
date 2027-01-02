// The cups of the files in the mode Cup (ml/cup_draw.h): who takes part as the files have it and by lot, and each cup played to its end without a person's
// hand. The groups of EURO and of the Asian cup are the original's own pages (captures of 2 January 2027). Usage: licensed_cups <exe>; needs PES_DATA.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "career_session.h"
#include "ml/career_setup.h"
#include "ml/competition_day.h"
#include "ml/competition_mode.h"
#include "ml/creation_continental.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "pc/construct_competition.h"
#include "pc/construct_world.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main(int argc, char** argv) try {
  using Mode = ml::World::Mode;
  using Names = std::vector<std::string>;
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("PES_DATA unset: skipped\n"); return 77; }
  if (argc < 2) return 2;
  const platform::CareerSession s(data, argv[1], "eng");
  const ml::World base = platform::world_of_matches(s.vfs, s.exe);
  const auto load = platform::load_regulations(s.vfs, s.exe);
  const auto team = [&](const std::string& name) {
    const auto at = std::find_if(base.teams.begin(), base.teams.end(), [&](const ml::Team& x) { return s.names.team(x.handle) == name; });
    if (at == base.teams.end()) throw std::runtime_error(name);
    return at->handle;
  };
  struct Case { int competition; std::string person; size_t teams, groups, matches; };
  const std::vector<Case> cases{{33, "BELGIUM", 24, 6, 51},         {2, "ARSENAL", 32, 8, 125},      {3, "ANDERLECHT", 48, 12, 205}, {5, "RIVER PLATE", 32, 8, 125},
                                {8, "SEOUL", 32, 8, 126},           {27, "ALBANIA", 32, 8, 64},      {36, "NIGERIA", 14, 0, 14},     {34, "BRAZIL", 12, 3, 26},
                                {35, "JAPAN", 16, 4, 32}};
  for (const Case& c : cases) {
    Mode m;
    m.kind = Mode::Kind::cup, m.competition = c.competition, m.people = {team(c.person)};
    const ml::World empty = platform::world_of_competition(s.vfs, s.exe, base, m);
    const int first = ml::entrants_regulation(m);
    for (const bool by_lot : {false, true}) {
      ml::Career game;
      game.world = empty;
      game.rng = ml::creation_generator(uint32_t(c.competition));
      platform::draw_teams(s.vfs, s.exe, base, game.world, s.tables, game.rng, by_lot);
      const auto list = ml::entrants_of(game.world);
      const std::set<uint32_t> each(list.begin(), list.end());
      const auto groups = ml::groups_of(game.world, first);
      std::printf("cup %d %s: %zu teams, %zu groups, %zu regulations\n", c.competition, by_lot ? "by lot" : "of the files", list.size(), groups.size(), game.world.regs.size());
      CHECK(list.size() == c.teams && each.size() == c.teams && groups.size() == c.groups && each.count(m.people[0]) && !each.count(pes::competition::kInvalidTeamHandle));
      const auto group = [&](size_t g) { Names out; for (size_t i = 0; i < ml::kGroupSize; ++i) out.push_back(s.names.team(list.at(g * ml::kGroupSize + i))); return out; };
      for (size_t i = 0; i < list.size(); ++i) std::printf("%s%s", s.names.team(list[i]).c_str(), c.groups && i % ml::kGroupSize == ml::kGroupSize - 1 ? "\n" : ", ");
      std::printf("\n");
      if (!by_lot && c.competition == 33) {
        CHECK((group(0) == Names{"TURKEY", "ITALY", "WALES", "SWITZERLAND"}));
        CHECK((group(1) == Names{"DENMARK", "FINLAND", "BELGIUM", "RUSSIA"}));
      }
      if (by_lot && c.competition == 8)
        for (size_t i = 0; i < list.size(); ++i) {
          const int32_t a = ml::association_key(base, list[i]);
          CHECK(!ml::in_asian_half(i < list.size() / 2 ? 0 : 1, a));   // the west in the first four groups, the east in the others
        }

      auto trouble = platform::begin_competition(s.vfs, s.exe, base, game.world, s.tables, game.rng);
      for (const auto& x : platform::validate_world(game.world)) trouble.push_back(x);
      int stops = 0;
      for (; stops < 60 && !ml::cup_over(game.world); ++stops) {
        const uint32_t before = game.world.date;
        ml::competition_next(game, s.tables, ml::make_date(2030, 1, 1), [&](const ml::RunEvent& e, const ml::World&, const pes::competition::Xorshift128&) {
          if (e.day) trouble.insert(trouble.end(), e.day->unsupported.begin(), e.day->unsupported.end());
        });
        if (game.world.date == before) break;
      }
      std::printf("  over %d on %d.%d.%d after %d stops, %zu matches\n", ml::cup_over(game.world), ml::date_day(game.world.date), ml::date_month(game.world.date), ml::date_year(game.world.date),
                  stops, game.world.matches.size());
      CHECK(ml::cup_over(game.world) && game.world.matches.size() == c.matches);
      for (const auto& x : std::set<std::string>(trouble.begin(), trouble.end())) { std::printf("  trouble: %s\n", x.c_str()); ++fails; }
    }
  }
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("error: %s\n", e.what());
  return 1;
}
