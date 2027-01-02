#include "pc/construct_competition.h"

#include <algorithm>
#include <map>
#include <stdexcept>
#include <utility>

#include "formats/pesdb/pesdb.h"
#include "ml/calendar_fill.h"
#include "ml/career_contracts.h"
#include "ml/career_formations.h"
#include "ml/career_view.h"
#include "ml/cup_draw.h"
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
  const auto kickoff = read_kickoff_table(exe);
  auto table = ml::mode_regulations(load_regulations(vfs, exe), kickoff, mode);
  if (table.empty()) throw std::runtime_error("competition " + std::to_string(mode.competition) + " is not offered by this mode");
  if (ml::own_rules(mode) || mode.kind == ml::World::Mode::Kind::cup) {
    for (ml::Regulation& r : table) r.teams.clear();
  } else {
    std::map<uint32_t, uint32_t> handle;
    for (const ml::Team& t : w.teams) handle.emplace(ml::view::team_id(t.handle), t.handle);
    ml::fill_entry_lists(table, kickoff, w.entry_keys, handle);
  }
  ml::set_regulation_state(w, table);
  ml::set_people(w, mode.people);
  w.matches.clear();
  w.day_matches.assign(366, {});
  w.last_results.emplace();
  return w;
}

namespace {
// The teams of the groups by their places (CompetitionEntry.bin): a row's own regulation is the group, the high byte of its number the place from 1 on.
std::map<int, std::vector<uint32_t>> places_of_groups(const pes::vfs::Vfs& vfs) {
  const auto file = vfs.read("common/etc/pesdb/CompetitionEntry.bin");
  std::map<int, std::vector<uint32_t>> out;
  for (const pesdb::CompetitionEntry& e : pesdb::parse_entries(file.data(), file.size())) {
    const size_t place = e.slot >> 8 & 0xFF;
    if (place == 0) continue;
    auto& group = out[int(e.row_id >> 16)];
    if (group.size() < place) group.resize(place, ~0u);
    group[place - 1] = e.team_id;
  }
  return out;
}

// What ml/cup_draw.h draws from, kept together for as long as the draw looks at it.
struct CupFiles {
  CupFiles(const pes::vfs::Vfs& vfs, const std::string& exe) : load(load_regulations(vfs, exe)), kickoff(read_kickoff_table(exe)), places(places_of_groups(vfs)) {}
  ml::CupDraw of(const ml::World& base, const ml::World& w, const ml::MlTables& t) const {
    return {.files = base, .tables = t, .load = load, .kickoff = kickoff, .places = places, .regulation = ml::entrants_regulation(w.mode), .people = w.mode.people};
  }
  std::vector<ml::Regulation> load;
  pes::competition::KickoffTable kickoff;
  std::map<int, std::vector<uint32_t>> places;
};
bool licensed_cup(const ml::World& w) { return w.mode.kind == ml::World::Mode::Kind::cup && !ml::own_rules(w.mode); }
}  // namespace

void draw_teams(const pes::vfs::Vfs& vfs, const std::string& exe, const ml::World& base, ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng,
                bool by_lot) {
  if (licensed_cup(w)) {
    const CupFiles files(vfs, exe);
    const ml::CupDraw cup = files.of(base, w, t);
    ml::set_entrants(w, by_lot ? ml::cup_by_lot(cup, rng) : ml::cup_of_files(cup, rng));
    return;
  }
  const auto pool = ml::konami_pool(w, ml::konami_entry_keys(load_regulations(vfs, exe), read_kickoff_table(exe)));
  ml::set_entrants(w, ml::draw_entrants(w, t.development, pool, rng));
}

std::vector<std::string> begin_competition(const pes::vfs::Vfs& vfs, const std::string& exe, const ml::World& base, ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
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
  const auto keys = ml::mode_event_keys(w, t.competitions);
  if (licensed_cup(w) && ml::entrants_regulation(w.mode) == 5) {
    const CupFiles files(vfs, exe);
    w.mode.further = ml::further_clubs(files.of(base, w, t), ml::entrants_of(w));
  }
  if (ml::own_rules(w.mode) || !league) {
    ml::build_own_fixtures(w, t, keys, rng);
  } else {
    const auto built = ml::run_creation_build(w, t, rng, w.year, keys);
    issues.insert(issues.end(), built.issues.begin(), built.issues.end());
    if (built.undated) issues.push_back(std::to_string(built.undated) + " matches without a date");
  }
  return issues;
}

}  // namespace pes::platform
