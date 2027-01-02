// Constructor stage K3: the career's player population, club squads and loan fields built from the installed files
// (platform::construct_world: the loan loader, then the K7 remap and normalisation, then ml::return_expired_loans), compared with the
// probe 52 creation boundary (Arsenal run 1, 1 July 2020). The dump is the expected result only. Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted: the population and record order (17,289 of 17,289); the 659 team handles; every squad and loan field equal for every player and
// every club roster equal in order (exact since K7, 2026-11-25). The national rosters are reported only: the setup empties them and a later step not read picks them again.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/world_diff.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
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
  // the constructor's own order: the loan loader, the setup regulations, K7 (remap, normalisation), then the loan returns
  const auto c = platform::construct_world(v, exe, 101, kSeed52, ref);  // Arsenal, as in probe 52 run 1
  const ml::World& got = c.world;
  const auto& rep = c.squads;
  std::printf("population %zu (reference %zu); loans held %zu, returned %zu\n", got.players.size(), ref.players.size(), rep.loaded, rep.returned);
  CHECK(got.players.size() == ref.players.size());
  size_t order = 0, handles = 0;
  for (size_t i = 0; i < ref.players.size() && i < got.players.size(); ++i) order += ref.players[i].id30 == got.players[i].id30;
  for (size_t i = 0; i < ref.teams.size() && i < got.teams.size(); ++i) handles += ref.teams[i].handle == got.teams[i].handle;
  std::printf("record order %zu of %zu; team handles %zu of %zu\n", order, ref.players.size(), handles, ref.teams.size());
  CHECK(order == ref.players.size() && handles == ref.teams.size());

  const auto d = ml::compare_worlds(ref, got, {});
  // Exact since 2026-11-25 (K7: the returns run on the normalised loan ends, after the contract remap). The two players that differed
  // before (61470 and 117642, floors 17,287 / 17,288) now equal the dump.
  const std::map<std::string, size_t> floor = {{"player.team0", 17289}, {"player.club164", 17289}, {"player.loan_owner", 17289},
                                               {"player.loan_end", 17289}, {"player.loan_bit", 17289}};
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
  CHECK(club_eq == club_n);  // every club roster in order (554 of 556 before K7)
  size_t shirts = 0, wanted = 0, in_nation = 0, with_wish = 0;
  for (size_t i = 0; i < ref.players.size() && i < got.players.size(); ++i) {
    shirts += ref.players[i].shirt == got.players[i].shirt;
    wanted += ref.players[i].shirt_wanted == got.players[i].shirt_wanted;
    in_nation += ref.players[i].nation_shirt_wanted == got.players[i].nation_shirt_wanted;
    with_wish += ref.players[i].nation_shirt_wanted != 0;
    if (static size_t shown = 0; ref.players[i].shirt != got.players[i].shirt && shown < 8 && ++shown)
      std::printf("  player %u: number %d -> %d, wanted %d -> %d\n", ref.players[i].id30, ref.players[i].shirt, got.players[i].shirt, ref.players[i].shirt_wanted, got.players[i].shirt_wanted);
  }
  std::printf("shirt numbers: %zu of %zu equal, the wanted ones %zu, those wanted in the national teams %zu (%zu have one)\n", shirts, ref.players.size(), wanted, in_nation, with_wish);
  CHECK(shirts == ref.players.size() && wanted == ref.players.size() && in_nation == ref.players.size() && with_wish > 1000);
  std::printf(fails ? "FAILED\n" : "career_squads ok\n");
  return fails ? 1 : 0;
}
