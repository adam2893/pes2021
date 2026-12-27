// Day-by-day replay of a captured career whose manager has a club and a national team (laboratory run r3: Liverpool, Spain from 5 August 2022): each
// captured stop is loaded, played to the next one with the captured results of his own matches, and compared. Computer matches and the generator are the
// port's own, so only what follows from rules is checked: kExact must be equal in every step but the ones kKnown names. PES_DRIFT=1 prints every field,
// PES_STEP=<yyyymmdd> the differences of the step that starts there. Skips (77) without PES_DATA / PES_PRIVATE.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "ml/calendar.h"
#include "ml/manager_offers.h"
#include "ml/ml_day.h"
#include "ml/standings_world.h"
#include "ml/title_race.h"
#include "ml/world_diff.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;

// What does not depend on the computer matches, the computer clubs' transfers or the generator.
static const std::set<std::string> kExact = {
    "calendar.date", "calendar.day", "calendar.year", "club last_played", "club stamina", "club f13c", "competition.entry_keys", "competition.reg2_teams",
    "dev.phase_mark", "dev.present", "finance.attendance", "finance.dest", "finance.expense", "finance.fans", "finance.level", "finance.loaded",
    "finance.season_a", "finance.season_b", "finance.season_date", "manager.job", "manager.posts",
    "objectives.flag", "objectives.state", "player.f144", "player.f147", "player.f148", "player.f149", "player.home_club",
    "player.stored_age", "player.stored_rating", "settings.first_window",
    "settings.negotiation", "settings.stops", "settings.transfer_frequency", "team.country", "team.national", "team.non_club", "team.order", "team.parent",
    "team.pool_first", "team.stadium", "team.tier", "team.user"};
// Steps in which one of them differs for a reason that is recorded.
static const std::map<std::pair<std::string, std::string>, const char*> kKnown = {
    {{"20230101", "club f13c"}, "the awards of early January (+50 to +140 popularity for 309 players) are not ported"},
    {{"20230101", "finance.fans"}, "follows from the popularity of the squad"},
    {{"20230509", "objectives.state"}, "the cup final's objective is given by the game's second generator (clock); giving one clears those finished a month ago"},
};

// The titles his club plays for depend on the other clubs' results, which are the port's own in the replay. So they are judged on the captured ones: the
// entries of the stop before, on the day of his last match of the competition, with the matches of later days not yet played. True when all agree.
static bool titles_agree(const World& before, const World& ref) {
  for (const TitleRace& want : ref.title_races) {
    uint32_t day = 0;
    for (const Match& m : ref.matches)
      if (m.reg == want.reg && m.recorded && (m.home == ref.manager_club || m.away == ref.manager_club) && day_number(m.date) >= day_number(before.date) &&
          day_number(m.date) < day_number(ref.date)) day = m.date;
    World w = ref;
    w.title_races = before.title_races;
    if (day) {
      for (Match& m : w.matches)
        if (m.reg == want.reg && m.recorded && day_number(m.date) > day_number(day)) {
          const int d = m.goals.home - m.goals.away;
          m.recorded = m.played = false;
          competition_slot(*w.team_of(m.home), m.reg)->points -= d > 0 ? 3 : d == 0;
          competition_slot(*w.team_of(m.away), m.reg)->points -= d < 0 ? 3 : d == 0;
        }
      w.date = day;
      title_races_open(w), title_races_after_match(w);
      w.date = ref.date;
    }
    title_races_open(w);  // on the day reached, when he has a match on it
    const TitleRace* got = title_race_of(w, want.reg);
    if (!got || !(*got == want)) return false;
  }
  return true;
}

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
  return pes::platform::load_ml_world(e);
}

int main(int argc, char** argv) {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) return 77;
  MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t.competitions.derbies = pes::platform::read_derbies(data);
  std::vector<std::string> stops;
  const std::string prefix = argc > 1 ? argv[1] : "r3_202";
  for (const auto& f : std::filesystem::directory_iterator(std::string(priv) + "/s1e/cap"))
    if (const std::string n = f.path().filename().string(); n.starts_with(prefix) && n.ends_with(".bin")) stops.push_back(f.path().string());
  std::sort(stops.begin(), stops.end());
  struct Count { int pairs = 0, equal = 0; std::string first; };
  std::map<std::string, Count> fields[2];  // steps without and with a match of his national team
  int pairs = 0, late = 0, bad_fields = 0;
  for (size_t i = 0; i + 1 < stops.size(); ++i) {
    const World before = load(stops[i]);
    World w = before;
    const World ref = load(stops[i + 1]);
    if (!w.user_team() || w.job.dismissed) continue;
    if (ref.date == make_date(int(ref.date & 0xFFFF), 7, 1)) continue;  // the season switch is not a part of run_day
    const std::string step = stops[i].substr(stops[i].size() - 12, 8) + " > " + stops[i + 1].substr(stops[i + 1].size() - 12, 8);
    const auto his = [&](uint32_t h) { const Team* tm = w.team_of(h); return tm && tm->user; };
    bool national = false;
    std::map<uint32_t, const Match*> played;
    for (const Match& m : ref.matches) played[m.record] = &m;
    for (Match& m : w.matches)
      if (!m.recorded && (his(m.home) || his(m.away)))
        if (const auto it = played.find(m.record); it != played.end() && it->second->recorded) {
          m.recorded = true, m.fin_done = false, m.goals = it->second->goals;
          for (size_t side = 0; side < 2; ++side) {
            m.lineup[side].clear();
            for (const auto& e : it->second->result[side]) if (e.played) m.lineup[side].push_back(uint32_t(e.ref));
          }
          national |= w.team_of(m.home)->national;
        }
    // The post he took in the step: open offers are not part of a capture, so the one he took is put in.
    if (ref.national_job != w.national_job && ref.national_job != pes::competition::kInvalidTeamHandle) {
      w.manager_offers.nations.push_back({ref.national_job, w.date, w.date});
      choose_offer(w, ref.national_job);
    }
    // The national offers he let pass: they end his post.
    if (ref.national_job != w.national_job && ref.national_job == pes::competition::kInvalidTeamHandle)
      w.manager_offers.nations.push_back({w.national_job, w.date, w.date});
    if (ref.manager_club != w.manager_club) {
      w.manager_offers.clubs.push_back({ref.manager_club, w.date, w.date});
      choose_offer(w, ref.manager_club);
    }
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    bool forced = false;
    for (int k = 0; k < 40 && day_number(w.date) < day_number(ref.date); ++k) {
      MlOptions opt;
      opt.user_match_morale = opt.objective_cycle = true;
      const int64_t next = next_stop_day(w, t.competitions, day_number(w.date));
      if (next == 0 || next > day_number(ref.date)) opt.stop_date = ref.date, forced = true;
      const uint32_t from = w.date;
      DayReport rep;
      run_day(w, t, rng, &rep, opt);
      if (std::getenv("PES_STEP") && step.starts_with(std::getenv("PES_STEP"))) {
        std::printf("   day %x:", from);
        for (int id : rep.objectives.activated) std::printf(" given %d", id);
        for (int id : rep.objectives.reset) std::printf(" reset %d", id);
        std::printf("\n");
      }
    }
    if (w.date != ref.date) { ++late; std::printf("%s: the port stops elsewhere\n", step.c_str()); continue; }
    ++pairs;
    if (before.manager_club == ref.manager_club && !titles_agree(before, ref)) ++bad_fields, std::printf("BAD  %s titles on the captured results\n", step.c_str());
    WorldDiff d = compare_worlds(ref, w);
    const auto add = [&](const std::string& name, size_t bad, const std::string& example) {
      Count& c = fields[national][name];
      ++c.pairs, c.equal += bad == 0;
      if (bad && c.first.empty()) c.first = step + " " + std::to_string(bad) + ": " + example;
      if (bad && kExact.contains(name) && !kKnown.contains({step.substr(0, 8), name}))
        ++bad_fields, std::printf("BAD  %s %s: %zu differ, %s\n", step.c_str(), name.c_str(), bad, example.c_str());
    };
    if (std::getenv("PES_STEP") && step.starts_with(std::getenv("PES_STEP")))
      for (const FieldStat& f : d.fields)
        if (!f.same()) for (const std::string& e : f.examples) std::printf("   %s %s\n", f.field.c_str(), e.c_str());
    for (const FieldStat& f : d.fields) add(f.field, f.compared - f.equal + f.only_ref + f.only_got, f.examples.empty() ? "" : f.examples[0]);
    for (const Team& tm : w.teams) {  // the players of his two teams
      if (!tm.user) continue;
      const std::string who = tm.national ? "nation" : "club";
      size_t stamina = 0, morale = 0, last = 0, f13c = 0;
      std::string e[4];
      for (uint32_t idx : tm.roster) {
        const Player &a = ref.players[idx], &b = w.players[idx];
        const auto cmp = [&](size_t& n, std::string& x, long g, long p) { if (g != p) { if (!n++) x = std::to_string(idx) + " " + std::to_string(g) + " -> " + std::to_string(p); } };
        cmp(stamina, e[0], a.stamina, b.stamina), cmp(morale, e[1], a.morale, b.morale), cmp(last, e[2], pes::ml::last_played_match(ref, idx, ref.date), pes::ml::last_played_match(w, idx, w.date)), cmp(f13c, e[3], a.f13c, b.f13c);
      }
      add(who + " stamina", stamina, e[0]), add(who + " morale", morale, e[1]), add(who + " last_played", last, e[2]), add(who + " f13c", f13c, e[3]);
    }
  }
  std::printf("%d steps, %d stop elsewhere, %d unexpected differences\n", pairs, late, bad_fields);
  if (std::getenv("PES_DRIFT"))
    for (const auto& [name, c] : fields[0]) {
      const Count& n = fields[1][name];
      std::printf("%-28s other %2d/%2d  national %2d/%2d  %s | %s\n", name.c_str(), c.equal, c.pairs, n.equal, n.pairs, c.first.substr(0, 130).c_str(), n.first.substr(0, 130).c_str());
    }
  return late || bad_fields || !pairs;
}
