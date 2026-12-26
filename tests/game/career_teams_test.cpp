// Constructor stage K2: the team records built from the installed files (platform::career_team_files, ml::build_teams), compared with the
// probe 52 creation boundary (Arsenal run 1, 1 July 2020, before the automatic July) through ml::compare_worlds. The dump is the expected
// result only. Unit checks of ml::club_slot always; the data checks need PES_DATA and PES_PRIVATE (skips with 77 otherwise).
//
// Asserted: the record order and every handle (659 of 659); every team field outside BuiltTeams::provisional equals the reference (World
// Selection's class 2 comes from Team.bin bit 669, K3), the stadium through the data_st_list.bin availability set; the club ranking table and rank bytes.
// Unit checks of ml::team_stadium are synthetic cases (not from game data).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/career_teams.h"
#include "ml/world_diff.h"
#include "pc/career_files.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void unit() {
  const std::set<int> league = {7, 13, 16, 50};
  CHECK(ml::club_slot({}, league) == ml::kNoSlot);
  CHECK(ml::club_slot({7, 23, 31}, league) == 7);        // league club in a cup and the CL
  CHECK(ml::club_slot({13, 26, 37}, league) == 13);      // a league beats the Libertadores pool (26 -> 73)
  CHECK(ml::club_slot({26}, league) == 73);              // Libertadores only: pool 73
  CHECK(ml::club_slot({30, 79, 80}, league) == 70);      // AFC entrant: pool 70; 76-80 dropped
  CHECK(ml::club_slot({31, 50}, league) == 50);          // D2 club in the cup: the league, not the first key
  CHECK(ml::club_slot({0, 45, 78}, league) == 0);        // a nation: first key
  CHECK(ml::club_slot({16}, league, true) == 16);
  CHECK(ml::club_slot({16}, league, false) == 69);       // fake Europe folded into the European pool
  CHECK(ml::club_slot({17}, league, false) == 73);
  CHECK(ml::club_slot({78, 79}, league) == ml::kNoSlot); // only aggregate keys
  // build_teams: record order (clubs, nations by slot then name, the rest), handles, stadium 0
  std::vector<ml::TeamFile> clubs(1), others(3);
  clubs[0].id = 101; clubs[0].keys = {7}; clubs[0].stadium = 0; clubs[0].rank = 1; clubs[0].rank_byte = 9;
  others[0].id = 5; others[0].name = "B"; others[0].national = true; others[0].cls = 1; others[0].keys = {1};
  others[1].id = 4971; others[1].name = "SPECIAL";
  others[2].id = 6; others[2].name = "A"; others[2].national = true; others[2].cls = 1; others[2].keys = {1};
  const auto b = ml::build_teams(clubs, others, league, 101);
  CHECK(b.teams.size() == 4);
  CHECK(b.teams[0].handle == (101u << 14) && b.teams[0].kind == 7 && b.teams[0].user && b.teams[0].stadium == 29);
  CHECK(b.teams[1].handle == (6u << 14 | 1) && b.teams[2].handle == (5u << 14 | 2));  // nations by name within slot 1
  CHECK(b.teams[3].kind == ml::kNoSlot && b.teams[3].roll_skipped && !b.teams[3].non_club);
  CHECK(b.teams[1].non_club && b.teams[2].non_club && !b.teams[0].non_club);
  CHECK(b.club_ranking == std::vector<uint32_t>{101u << 14} && b.club_rank_byte.at(101u << 14) == 9);
  // team_stadium (Pesdb_LoadTeams rule; synthetic cases): 0 and ids missing from the available set become 0x1D, no set skips the test
  const std::set<uint16_t> avail{2, 5, 300};
  CHECK(ml::team_stadium(0, &avail) == 0x1D && ml::team_stadium(0, nullptr) == 0x1D);
  CHECK(ml::team_stadium(5, &avail) == 5 && ml::team_stadium(300, &avail) == 300);
  CHECK(ml::team_stadium(7, &avail) == 0x1D && ml::team_stadium(7, nullptr) == 7);
  const auto bs = ml::build_teams(clubs, others, league, 101, true, &avail);
  CHECK(bs.teams[0].stadium == 0x1D);
  std::vector<ml::TeamFile> c2 = clubs;
  c2[0].stadium = 9;  // not in the set
  CHECK(ml::build_teams(c2, others, league, 101, true, &avail).teams[0].stadium == 0x1D);
  c2[0].stadium = 300;
  CHECK(ml::build_teams(c2, others, league, 101, true, &avail).teams[0].stadium == 300);
}

int main() {
  unit();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: data checks skipped\n"); return fails ? 1 : 77; }
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty()) { std::printf("probe 52 dump missing: data checks skipped\n"); return fails ? 1 : 77; }
  const ml::World ref = platform::load_ml_world(e);

  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const auto clubs = platform::career_clubs(v, exe);
  const auto tf = platform::career_team_files(v, exe, clubs);
  const uint32_t user = 101;  // the career's chosen club: Arsenal (Team.bin id 101), as in probe 52 run 1
  // The available-stadium set from the identified source file (probe 61: the resource Stadium_BuildAvailableSet reads, 212 bytes).
  const auto stadiums = platform::stadium_list(v);
  CHECK(stadiums && stadiums->size() == 53);
  size_t missing = 0;
  for (const auto& t : tf.clubs) missing += t.stadium != 0 && stadiums && !stadiums->count(uint16_t(t.stadium));
  for (const auto& t : tf.others) missing += t.stadium != 0 && stadiums && !stadiums->count(uint16_t(t.stadium));
  std::printf("available stadiums %zu; non-zero team stadiums missing from the set: %zu\n", stadiums ? stadiums->size() : 0, missing);
  const ml::BuiltTeams b = ml::build_teams(tf.clubs, tf.others, tf.league_keys, user, true, stadiums ? &*stadiums : nullptr);
  ml::World got;
  got.teams = b.teams;
  got.coaches = b.coaches;
  got.club_ranking = b.club_ranking;
  got.club_rank_byte = b.club_rank_byte;
  got.club_rank_points = b.club_rank_points;
  std::printf("teams built %zu (reference %zu): %zu clubs, %zu others; league keys %zu; user team %u\n", got.teams.size(), ref.teams.size(),
              tf.clubs.size(), tf.others.size(), tf.league_keys.size(), user);
  CHECK(got.teams.size() == ref.teams.size());

  size_t order_same = 0;
  for (size_t i = 0; i < ref.teams.size() && i < got.teams.size(); ++i) order_same += ref.teams[i].handle == got.teams[i].handle;
  std::printf("record order and handles: %zu of %zu\n", order_same, ref.teams.size());
  CHECK(order_same == ref.teams.size());

  const auto d = ml::compare_worlds(ref, got, b.provisional);
  std::printf("team fields:\n");
  for (const auto& s : d.fields) {
    const bool team = s.field.rfind("team.", 0) == 0, rank = s.field.rfind("ranking.club", 0) == 0;
    if (!team && !rank) continue;
    const char* cls = s.cls == ml::FieldClass::Provisional ? "provisional" : s.cls == ml::FieldClass::Drawn ? "drawn" : "deterministic";
    std::printf("  %-24s %-13s %4zu of %4zu equal%s\n", s.field.c_str(), cls, s.equal, s.compared, s.equal == s.compared ? "" : "  <-");
    if (s.cls != ml::FieldClass::Deterministic) continue;
    CHECK(s.equal == s.compared && s.only_ref == 0 && s.only_got == 0);
  }
  std::printf(fails ? "FAILED\n" : "career_teams ok\n");
  return fails ? 1 : 0;
}
