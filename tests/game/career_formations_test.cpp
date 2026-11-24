// Constructor stage K4: formation positions and starting slots built from the installed files and the exe (platform::career_formation_positions,
// read_lineup_rebuild_kinds, ml::build_creation_formations) after the K1-K3 builds, compared with the probe 52 creation boundary (Arsenal run 1,
// 1 July 2020). The dump is the expected result only. Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted: positions for 659 of 659 teams; the K3 rosters reproduced by the replay; the club starting XIs (slots 0-10) and full slot maps not
// below the counts measured when the step was written. Reported, not asserted: national and other non-club teams (their squad pick is not
// ported, rosters empty), the clubs per creation step, and the bench order (the unread lineup finaliser).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "ml/career_formations.h"
#include "ml/career_squads.h"
#include "ml/career_teams.h"
#include "pc/career_files.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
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
  got.teams = ml::build_teams(tf.clubs, tf.others, tf.league_keys, 101).teams;  // Arsenal, as in probe 52 run 1
  const auto bp = ml::build_players(files, clubs);
  got.players = bp.players;
  got.dev = bp.dev;
  std::map<uint32_t, std::vector<uint32_t>> rosters;
  for (const auto& [id, c] : clubs) rosters[id] = c.roster;  // PlayerAssignment squad order
  const auto sq = ml::build_creation_squads(got.players, files, got.teams, rosters, 20200701);
  for (ml::Team& t : got.teams) t.user = (t.handle >> 14) == 101;

  ml::FormationInput in;
  in.positions = platform::career_formation_positions(v);
  in.file_rosters = rosters;
  in.returns = sq.returns;
  const auto kinds = platform::read_lineup_rebuild_kinds(exe);
  in.rebuild_kinds.insert(kinds.begin(), kinds.end());
  in.rating = platform::read_rating_tables(exe);
  CHECK(!kinds.empty() && in.rating.complete());
  std::printf("rebuild kinds from the exe:");
  for (int k : kinds) std::printf(" %d", k);
  const auto rep = ml::build_creation_formations(got, in);
  std::printf("\npositioned %zu, kind rebuilds %zu, returns replayed %zu, roster mismatches %zu\n", rep.positioned, rep.kind_rebuilds, rep.returns,
              rep.roster_mismatch);
  CHECK(rep.roster_mismatch == 0);

  size_t pos_eq = 0, n = 0;
  std::map<std::string, std::pair<size_t, size_t>> xi, full;  // group -> (equal, of)
  for (size_t i = 0; i < ref.teams.size() && i < got.teams.size(); ++i) {
    const auto& a = ref.teams[i];
    const auto& g = got.teams[i];
    ++n;
    pos_eq += a.pos == g.pos;
    if (a.non_club || !ml::is_club_team(a)) { ++xi["non-club (pick not ported)"].second; continue; }
    // ids per slot, so a roster that differs (the two K3 residuals) counts as different
    auto ids = [](const ml::World& w, const ml::Team& t, size_t k) {
      return t.slots[k] < t.roster.size() ? int64_t(w.players[t.roster[t.slots[k]]].id30) : -1;
    };
    bool x = true, all = true;
    for (size_t k = 0; k < 40; ++k) {
      const bool eq = ids(ref, a, k) == ids(got, g, k);
      if (k < 11) x = x && eq;
      all = all && eq;
    }
    static const char* kStep[] = {"none", "load order", "kind rebuild", "loss repair", "return rebuild"};
    const std::string grp = std::string("clubs, last step ") + kStep[rep.last_step[i]];
    xi[grp].first += x; ++xi[grp].second;
    xi["clubs, all"].first += x; ++xi["clubs, all"].second;
    full["clubs, all"].first += all; ++full["clubs, all"].second;
    full[grp].first += all; ++full[grp].second;
    if (!all && rep.last_step[i] != ml::FormationReport::kRepair) {
      std::vector<int64_t> ra, rg;
      for (uint32_t k : a.roster) ra.push_back(ref.players[k].id30);
      for (uint32_t k : g.roster) rg.push_back(got.players[k].id30);
      std::printf("  differs (%s): team %u, roster %s, XI %s\n", kStep[rep.last_step[i]], a.handle >> 14, ra == rg ? "equal" : "differs",
                  x ? "equal" : "differs");
    }
  }
  std::printf("positions %zu of %zu\n", pos_eq, n);
  for (const auto& [k, c] : xi) std::printf("starting XI, %-28s %4zu of %4zu\n", k.c_str(), c.first, c.second);
  for (const auto& [k, c] : full) std::printf("all 40 slots, %-26s %4zu of %4zu\n", k.c_str(), c.first, c.second);
  CHECK(pos_eq == ref.teams.size());
  // Floors measured on 2026-11-23 (probe 52 run 1), after the mode 1 repair port (match::repair_lineup_slots): loss repairs 137 of 137 XIs and
  // full maps (were 132 and 106 with the mode 3 stand-in). The 2 XIs that differ are the clubs holding the K3 residual players 61470 and
  // 117642 (rosters differ). Full maps: 553 of 555 since 2026-11-24, when the user club 101's add path became the mode 1 repair of
  // Team_Squad_AddPlayer (was 552); the 2 that differ are the same two clubs.
  constexpr size_t kXiFloor = 553, kFullFloor = 553;
  CHECK(xi["clubs, all"].first >= kXiFloor);
  CHECK(full["clubs, all"].first >= kFullFloor);
  std::printf(fails ? "FAILED\n" : "career_formations ok\n");
  return fails ? 1 : 0;
}
