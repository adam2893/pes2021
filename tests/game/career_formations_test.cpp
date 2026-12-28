// Constructor stage K4: formation positions and starting slots built from the installed files and the exe (platform::career_tactics,
// read_lineup_rebuild_kinds, ml::build_creation_formations) after the K1-K3 and K7 builds (platform::construct_world), compared with the probe 52 creation boundary (Arsenal run 1,
// 1 July 2020). The dump is the expected result only. Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted: the three tactics blocks of 160 bytes for 659 of 659 teams, the six set-piece takers of every club and nation; the K3 rosters reproduced by the replay; the club starting XIs (slots 0-10) and full slot maps not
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
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
// The generator's seed word at probe 52's contract remap, recovered from the dump's 9,596 drawn contract years (oracle_prod seed: the only
// word of 2^32 that gives all of them).
constexpr uint64_t kSeed52 = 0x0005820F;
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
  // the constructor's own order: K1-K3, the setup regulations, K7 (remap, normalisation, loan returns), then K4 (FormationReport)
  const auto c = platform::construct_world(v, exe, 101, kSeed52, ref);  // Arsenal, as in probe 52 run 1
  const ml::World& got = c.world;
  const auto& rep = c.formations;
  std::printf("positioned %zu, kind rebuilds %zu, returns replayed %zu, roster mismatches %zu\n", rep.positioned, rep.kind_rebuilds, rep.returns,
              rep.roster_mismatch);
  CHECK(rep.roster_mismatch == 0);

  size_t blocks_eq = 0, unset = 0, club_takers = 0, clubs = 0, nation_takers = 0, nations = 0;
  std::map<std::string, std::pair<size_t, size_t>> xi, full;  // group -> (equal, of)
  for (size_t i = 0; i < ref.teams.size() && i < got.teams.size(); ++i) {
    const auto& a = ref.teams[i];
    const auto& g = got.teams[i];
    bool same = true;
    for (size_t b = 0; b < a.tactics.blocks.size(); ++b) {
      same = same && a.tactics.blocks[b].without_unset() == g.tactics.blocks[b];
      for (size_t k = 0; k < 160; ++k) unset += a.tactics.blocks[b].bytes[k] != g.tactics.blocks[b].bytes[k];
    }
    blocks_eq += same;
    if (a.national) ++nations, nation_takers += a.tactics.takers == g.tactics.takers;
    if (!a.non_club && ml::is_club_team(a)) {
      ++clubs;
      club_takers += a.tactics.takers == g.tactics.takers;
      if (a.tactics.takers != g.tactics.takers) {
        std::printf("  takers differ (%s): team %u:", rep.last_step[i] == ml::FormationReport::kLoad ? "load" : "chosen", a.handle >> 14);
        for (size_t k = 0; k < 6; ++k) std::printf(" %d/%d", a.tactics.takers[k], g.tactics.takers[k]);
        std::printf("\n");
      }
    }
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
  std::printf("tactics blocks %zu of %zu teams, all bytes but the never-set ones of an option, of which %zu differ; set-piece takers %zu of %zu clubs, %zu of %zu nations\n",
              blocks_eq, ref.teams.size(), unset, club_takers, clubs, nation_takers, nations);
  for (const auto& [k, c] : xi) std::printf("starting XI, %-28s %4zu of %4zu\n", k.c_str(), c.first, c.second);
  for (const auto& [k, c] : full) std::printf("all 40 slots, %-26s %4zu of %4zu\n", k.c_str(), c.first, c.second);
  CHECK(blocks_eq == ref.teams.size() && got.teams.size() == ref.teams.size());
  CHECK(club_takers == clubs && clubs == 555);
  CHECK(nation_takers == nations && nations == 102);
  // Floors: 555 of 555 since 2026-11-25 (K7). Before, the 2 clubs holding the K3 residual players 61470 and 117642 differed (553).
  constexpr size_t kXiFloor = 555, kFullFloor = 555;
  CHECK(xi["clubs, all"].first >= kXiFloor);
  CHECK(full["clubs, all"].first >= kFullFloor);

  // A career saved before version 40 (positions alone) gets its tactics back: captured careers of up to four years, coaches moved.
  const auto of_team = platform::career_tactics(v, exe);
  const auto team_of_coach = platform::teams_of_coaches(v);
  const auto rating = platform::read_rating_tables(exe);
  for (const char* image : {"/probe52/run1_edit52_dd.bin", "/probe48/edit48_7.bin", "/probe114/out/edit114_20240201.bin"}) {
    std::ifstream in(std::string(priv) + image, std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), {});
    if (bytes.empty()) { std::printf("FAIL capture missing: %s\n", image); ++fails; continue; }
    const ml::World game = platform::load_ml_world(bytes);
    ml::World old = game;
    const auto strip = [](team::Tactics& t) { const auto p = t.positions(); t = {}; t.set_positions(p); };
    for (ml::Team& t : old.teams) strip(t.tactics);
    for (ml::Coach& c : old.coaches) strip(c.tactics);
    const auto notes = ml::complete_tactics(old, of_team, team_of_coach, rating);
    const auto same = [](const team::Tactics& a, const team::Tactics& b) {
      for (size_t k = 0; k < 3; ++k) if (a.blocks[k].without_unset() != b.blocks[k].without_unset()) return false;
      return true;
    };
    size_t equal = 0, all = 0, manager = 0, managers = 0, moved = 0, takers = 0;
    for (size_t c = 0; c < game.coaches.size(); ++c) {
      const ml::Team *a = ml::team_of_coach(game, uint16_t(c)), *b = ml::team_of_coach(old, uint16_t(c));
      team::Tactics original = a ? a->tactics : game.coaches[c].tactics;
      // Byte +0x9C of the manager's first block is 1 from the first match day of his club on (438 captures; writer not read): not in an old save.
      if (game.coaches[c].id == ml::kManagerCoachId) original.blocks[0].bytes[0x9C] = 0;
      const bool ok = same(original, b ? b->tactics : old.coaches[c].tactics);
      if (game.coaches[c].id == ml::kManagerCoachId) { ++managers, manager += ok; continue; }
      if (a && a->kind == 0x7B) {  // the exhibition's sides: the original gives the world selection a preset (Tactic_ApplyFormationPreset, not read)
        if (!ok) std::printf("  exhibition side %u: other tactics than the files give\n", a->handle >> 14);
        CHECK(a->tactics.positions() == b->tactics.positions());
        continue;
      }
      ++all, equal += ok;
      const auto first = team_of_coach.find(game.coaches[c].id);
      moved += first != team_of_coach.end() && (!a || a->handle >> 14 != first->second);
      takers += a && a->tactics.takers == b->tactics.takers;
    }
    std::printf("%s without its tactics: %zu of %zu coaches get the game's back (%zu no longer at their first team), manager %zu of %zu records; takers chosen anew equal for %zu\n",
                image, equal, all, moved, manager, managers, takers);
    for (const auto& note : notes) std::printf("  %s\n", note.c_str());
    CHECK(equal == all && manager == managers && all > 650);
    CHECK(ml::complete_tactics(old, of_team, team_of_coach, rating).empty());  // nothing left to do
  }
  std::printf(fails ? "FAILED\n" : "career_formations ok\n");
  return fails ? 1 : 0;
}
