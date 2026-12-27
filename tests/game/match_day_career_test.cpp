// One career by the interface of matches (MD1, acceptance 3): every match of the manager is played outside the career by the stand-in, until there was a
// league match, a cup tie with extra time and penalties, a final and a match of his national team. Nothing is made up in between: the career is built
// from the game's files, only its two start numbers are chosen so that all four come early. After each match its record says what the report said.
//   match_day_career_test [<seed> <seasons at most>]      skips (77) without PES_DATA
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "match/stand_in.h"
#include "ml/career.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/manager_offers.h"
#include "ml/manager_posts.h"
#include "ml/scenes.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"
#include "scout/scout_day.h"
#include "vfs/vfs.h"

using namespace pes::ml;

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  const uint32_t seed = argc > 1 ? uint32_t(std::strtoul(argv[1], nullptr, 0)) : 1;
  const int seasons = argc > 2 ? std::atoi(argv[2]) : 3;
  constexpr uint32_t kFar = 1u << 24 | 1u << 16 | 9999u;
  constexpr int kFinal = 0x35;
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  MlTables t = pes::platform::read_ml_tables(exe);
  t.competitions.derbies = pes::platform::read_derbies(data);
  t.competitions.grounds = pes::platform::read_grounds(data);
  pes::platform::read_scout_countries(vfs, t.transfers.scout);
  pes::platform::CareerSettings settings;
  settings.coach = 136021;
  settings.stops = 31;  // no stops between matches and events
  const auto built = pes::platform::construct_world(vfs, exe, 101, seed, World{}, settings);
  if (!built.ok() || !built.s0) { std::printf("the career was not created\n"); return 1; }
  Career c;
  c.world = built.world;
  c.rng.s = built.rng.s;
  c.alt = pes::competition::XorshiftAlt::from_seed(seed);

  int bad = 0, matches = 0;
  struct Played { pes::match::Setup setup; pes::match::Report report; };
  std::vector<Played> today;
  std::map<std::string, std::string> first;  // kind, the first match of it
  c.play_match = [&](const pes::match::Setup& s) {
    today.push_back({s, pes::match::stand_in_match(s, t.development.rating)});
    return today.back().report;
  };
  career_loaded(c.world, t, played_options(c));
  const uint32_t begun = c.world.date;
  const auto complete = [&] { return first.count("league") && first.count("final") && first.count("nation") && first.count("penalties"); };
  while (!complete() && day_number(c.world.date) < day_number(begun) + 366 * seasons) {
    for (int id; (id = career_scene(c, t)) >= 0;) close_scene(c.world, t, scene_asks(t.scenes, id) ? std::optional<int>(0) : std::nullopt, c.rng);
    const auto& o = c.world.manager_offers;
    if (!o.nations.empty() && o.chosen_nation == view::kNoTeam && c.world.national_job == view::kNoTeam) choose_offer(c.world, o.nations.front().team);
    if (must_choose_club(c.world)) { if (o.clubs.empty()) break; choose_offer(c.world, o.clubs.front().team); }
    today.clear();
    if (career_next(c, t, kFar).steps == 0) { std::printf("FAIL the career stands still on %08x\n", c.world.date); return 1; }
    for (const Played& p : today) {
      ++matches;
      const auto m = std::find_if(c.world.matches.begin(), c.world.matches.end(), [&](const Match& x) { return x.record == p.setup.match.record && x.date == p.setup.match.date; });
      const view::Day d = view::day_of(p.setup.match.date);
      const auto& g = p.report.goals;
      char line[160];
      std::snprintf(line, sizeof line, "%04d-%02d-%02d regulation %d round %d leg %d: %d:%d, extra time %d:%d, penalties %d:%d", d.year, d.month, d.day, p.setup.competition, p.setup.round,
                    p.setup.rules.leg, g.home, g.away, g.et_home, g.et_away, g.pen_home, g.pen_away);
      if (m == c.world.matches.end()) { std::printf("  its record is gone: %s\n", line); continue; }  // a day that ends the season drops records
      const bool same = m->played && m->has_result && m->home_goals == g.home && m->away_goals == g.away && m->goals.et_home == g.et_home && m->goals.et_away == g.et_away &&
                        m->goals.pen_home == g.pen_home && m->goals.pen_away == g.pen_away && m->lineup[0].size() == 11 && m->lineup[1].size() == 11;
      if (!same) ++bad, std::printf("FAIL the record says something else: %s\n", line);
      if (p.setup.sides[0].managed == p.setup.sides[1].managed) ++bad, std::printf("FAIL not one side is his: %s\n", line);
      for (const auto& side : p.setup.sides)
        if (std::count(side.formation.begin(), side.formation.end(), 0) != 1) ++bad, std::printf("FAIL team %u has not one goalkeeper: %s\n", side.team >> 14, line);
      if (view::manager_view(c.world).league == p.setup.competition) first.emplace("league", line);
      if (g.pen_home || g.pen_away) first.emplace("penalties", line);
      if (p.setup.round == kFinal && p.setup.rules.leg == 2) first.emplace("final", line);
      const uint32_t his = p.setup.sides[0].managed ? p.setup.sides[0].team : p.setup.sides[1].team;
      if (const Team* team = c.world.team_of(his); team && team->national) first.emplace("nation", line);
    }
  }
  for (const auto& [kind, line] : first) std::printf("  %-10s %s\n", kind.c_str(), line.c_str());
  const view::Day d = view::day_of(c.world.date);
  std::printf("seed %u: %d matches to %04d-%02d-%02d, %s\n", seed, matches, d.year, d.month, d.day, complete() ? "all four kinds" : "not all four kinds");
  return bad || !complete() ? 1 : 0;
}
