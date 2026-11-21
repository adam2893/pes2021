// Constructor stage K3: the career's player population, club squads and loan fields built from the installed files
// (platform::career_team_files / career_player_files, ml::build_teams, ml::build_players, ml::build_creation_squads), compared with the
// probe 52 creation boundary (Arsenal run 1, 1 July 2020). The dump is the expected result only. Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted: the population and record order (17,289 of 17,289); the 659 team handles; each squad and loan field is counted (equal and
// different) and must not fall below the count measured when the step was written (two players differ, named below), so a regression
// fails. The national rosters are reported only: the setup empties them and a later step not read picks them again.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/career_squads.h"
#include "ml/career_teams.h"
#include "ml/world_diff.h"
#include "pc/career_files.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty()) { std::printf("probe 52 dump missing: skipped\n"); return 77; }
  const ml::World ref = platform::load_ml_world(e);

  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const auto clubs = platform::career_clubs(v, exe);
  const auto tf = platform::career_team_files(v, exe, clubs);
  const auto files = platform::career_player_files(v, exe, clubs, tf);
  ml::World got;
  const auto bt = ml::build_teams(tf.clubs, tf.others, tf.league_keys, 101);  // Arsenal, as in probe 52 run 1
  got.teams = bt.teams;
  const auto bp = ml::build_players(files, clubs);
  got.players = bp.players;
  got.dev = bp.dev;
  std::map<uint32_t, std::vector<uint32_t>> rosters;
  for (const auto& [id, c] : clubs) rosters[id] = c.roster;  // the ranked clubs' file rosters
  const auto rep = ml::build_creation_squads(got.players, files, got.teams, rosters, 20200701);
  std::printf("population %zu (reference %zu); loans loaded %zu, returned %zu\n", got.players.size(), ref.players.size(), rep.loaded, rep.returned);
  CHECK(got.players.size() == ref.players.size());
  size_t order = 0, handles = 0;
  for (size_t i = 0; i < ref.players.size() && i < got.players.size(); ++i) order += ref.players[i].id30 == got.players[i].id30;
  for (size_t i = 0; i < ref.teams.size() && i < got.teams.size(); ++i) handles += ref.teams[i].handle == got.teams[i].handle;
  std::printf("record order %zu of %zu; team handles %zu of %zu\n", order, ref.players.size(), handles, ref.teams.size());
  CHECK(order == ref.players.size() && handles == ref.teams.size());

  const auto d = ml::compare_worlds(ref, got, {});
  // Floors measured on 2026-11-21 (probe 52 run 1). The two players that differ: 61470, whose loan (end 2020-12-31) the game ends at the
  // setup (team0 the owner, loan_owner his loan club) by a step not read, and 117642, whose end 2021-12-31 the game holds as 2020-12-31.
  const std::map<std::string, size_t> floor = {{"player.team0", 17288}, {"player.club164", 17289}, {"player.loan_owner", 17288},
                                               {"player.loan_end", 17287}, {"player.post_draw", 17288}};
  std::printf("squad and loan fields (equal / compared, different):\n");
  for (const auto& s : d.fields) {
    const auto fl = floor.find(s.field);
    if (fl == floor.end()) continue;
    std::printf("  %-18s %5zu of %5zu equal, %zu differ\n", s.field.c_str(), s.equal, s.compared, s.compared - s.equal);
    CHECK(s.equal >= fl->second);
  }
  for (size_t i = 0, shown = 0; i < ref.players.size() && i < got.players.size() && shown < 5; ++i) {
    const auto& a = ref.players[i];
    const auto& g = got.players[i];
    if (a.team0 == g.team0 && a.loan_owner == g.loan_owner && a.loan_end == g.loan_end) continue;
    ++shown;
    std::printf("  player %u: team0 %#x -> %#x, loan_owner %#x -> %#x, loan_end %#x -> %#x\n", a.id30, a.team0, g.team0, a.loan_owner, g.loan_owner,
                a.loan_end, g.loan_end);
  }
  size_t club_eq = 0, club_n = 0, club_set = 0, nat_eq = 0, nat_n = 0;
  for (size_t i = 0; i < ref.teams.size() && i < got.teams.size(); ++i) {
    auto ids = [](const ml::World& w, const ml::Team& t) {
      std::vector<uint32_t> o;
      for (uint32_t k : t.roster) o.push_back(w.players[k].id30);
      return o;
    };
    const auto a = ids(ref, ref.teams[i]), g = ids(got, got.teams[i]);
    if (ref.teams[i].non_club) { ++nat_n; nat_eq += a == g; continue; }
    ++club_n;
    club_eq += a == g;
    club_set += std::multiset<uint32_t>(a.begin(), a.end()) == std::multiset<uint32_t>(g.begin(), g.end());
  }
  std::printf("club rosters: %zu of %zu equal in order, %zu as sets; national and special rosters (provisional, re-picked later): %zu of %zu\n",
              club_eq, club_n, club_set, nat_eq, nat_n);
  CHECK(club_eq >= 554);  // the two others hold or miss player 61470
  std::printf(fails ? "FAILED\n" : "career_squads ok\n");
  return fails ? 1 : 0;
}
