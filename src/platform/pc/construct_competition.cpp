#include "pc/construct_competition.h"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>

#include "ml/calendar_fill.h"
#include "ml/career_contracts.h"
#include "ml/career_formations.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/regulation_setup.h"
#include "ml/season_creation.h"
#include "pc/construct_world.h"
#include "pc/exe_tables.h"

namespace pes::platform {
namespace ml = pes::ml;

ml::World world_of_competition(const pes::vfs::Vfs& vfs, const std::string& exe, ml::World w, const ml::World::Mode& mode) {
  w.mode = mode;
  auto table = ml::mode_regulations(load_regulations(vfs, exe), mode);
  if (table.empty()) throw std::runtime_error("competition " + std::to_string(mode.competition) + " is not offered by this mode");
  if (ml::own_rules(mode)) {
    for (ml::Regulation& r : table) r.teams.clear();
  } else {
    std::map<uint32_t, uint32_t> handle;
    for (const ml::Team& t : w.teams) handle.emplace(ml::view::team_id(t.handle), t.handle);
    ml::fill_entry_lists(table, read_kickoff_table(exe), w.entry_keys, handle);
  }
  ml::set_regulation_state(w, table);
  ml::set_people(w, mode.people);
  w.matches.clear();
  w.day_matches.assign(366, {});
  w.last_results.emplace();
  return w;
}

void draw_teams(const pes::vfs::Vfs& vfs, const std::string& exe, ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
  const auto pool = ml::konami_pool(w, ml::konami_entry_keys(load_regulations(vfs, exe), read_kickoff_table(exe)));
  ml::set_entrants(w, ml::draw_entrants(w, t.development, pool, rng));
}

std::vector<std::string> begin_competition(const std::string& exe, ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
  std::vector<std::string> issues;
  const bool league = w.mode.kind == ml::World::Mode::Kind::league;
  bool august = false;
  if (league) {
    const auto start = ml::august_start(ml::user_calendar_type(w, t.competitions, w.manager_club));
    if (!start) issues.push_back("the league's calendar type has no established season start");
    august = start.value_or(true);
    ml::fill_creation_calendar(w, t.competitions, august, ml::user_calendar_class(w, t.competitions, w.manager_club), false);
  } else {
    ml::set_date(w, ml::make_date(2020, 1, 1));   // a cup has no calendar of events
  }
  w.season_start = w.duty_from = august ? ml::make_date(2020, 8, 1) : ml::make_date(2020, 1, 1);
  w.august_start = august;
  if (august) {   // MLSetup_RebuildLineupsByKind
    const auto kinds = read_lineup_rebuild_kinds(exe);
    for (ml::Team& team : w.teams)
      if (ml::is_club_team(team) && std::find(kinds.begin(), kinds.end(), team.kind) != kinds.end()) ml::rebuild_team_lineup(w, team, t.development.rating, 7);
  }
  const auto keys = ml::creation_event_keys(t.competitions, w.day, w.year);
  if (ml::own_rules(w.mode)) {
    ml::build_own_fixtures(w, t, keys, rng);
  } else if (league) {
    const auto built = ml::run_creation_build(w, t, rng, w.year, keys);
    issues.insert(issues.end(), built.issues.begin(), built.issues.end());
    if (built.undated) issues.push_back(std::to_string(built.undated) + " matches without a date");
  } else {
    issues.push_back("the licensed cups are not built yet");
  }
  return issues;
}

}  // namespace pes::platform
