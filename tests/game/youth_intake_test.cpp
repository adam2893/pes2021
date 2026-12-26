// The user's youth list at the season switch (YouthManager_PostPlayerLeaves, youth_intake.h) against two captures without draw logs:
// probe 42 (30 June -> 1 July 2021, dumps 7 -> 8) and probe 47 (2022, dumps 11 -> 12). The retirees' abilities after the season
// development are not known without draws, so the retirees are rated on their abilities before it: the kept and released youth
// players do not depend on that (youth players under 20 are not developed) and must equal the game's exactly; the picks must be
// retirees, 20 of them, and on probe 42 (every retiree of the first list is taken, step 1) the same ones. The exact check of the
// picks, their order and potential tables is in regen_test (probe 48). Needs PES_DATA and PES_PRIVATE; skips otherwise.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/rating.h"
#include "team/youth_intake.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// One switch: returns false when a dump is missing.
static bool check(const std::string& before, const std::string& after, bool picks_exact, const pes::team::RatingTables& rt) {
  const auto raw_a = slurp(before), raw_b = slurp(after);
  if (raw_a.empty() || raw_b.empty()) return false;
  const pes::ml::World A = pes::platform::load_ml_world(raw_a);
  std::vector<int> state_b(A.players.size()), age_b(A.players.size());
  {
    const pes::ml::World B = pes::platform::load_ml_world(raw_b);
    for (size_t i = 0; i < A.players.size(); ++i) { state_b[i] = int(B.players[i].w13c & 0xF); age_b[i] = B.players[i].age; }
  }
  const pes::ml::Team* ut = nullptr;
  for (const auto& tm : A.teams) if (tm.user) { ut = &tm; break; }
  CHECK(ut != nullptr);
  if (!ut) return true;
  auto grid = [&](size_t i) { std::array<int32_t, pes::team::kGetters> g; std::copy_n(A.dev[i].f.begin(), g.size(), g.begin()); return g; };
  auto to_player = [&](size_t i) {
    pes::team::IntakePlayer q;
    q.id = uint32_t(i);
    q.rating = pes::team::position_rating(grid(i), rt, 0xD, 2);
    q.cls = std::min(7, A.dev[i].f[0x30]);
    q.user_loan = A.players[i].loan_owner == ut->handle;
    q.same_region = A.players[i].f144 == uint32_t(ut->country);
    q.flag19 = A.players[i].f14a >> 3 & 1;
    return q;
  };
  std::vector<uint8_t> user_ratings;
  for (uint32_t i : ut->roster) user_ratings.push_back(uint8_t(pes::team::player_rating(grid(i), rt) & 0xFF));
  std::vector<pes::team::IntakePlayer> youth, retired;
  std::set<size_t> kept, released, picked;
  for (size_t i = 0; i < A.players.size(); ++i) {
    const int sa = int(A.players[i].w13c & 0xF);
    if (sa == 3 && A.players[i].age < 20) { youth.push_back(to_player(i)); (state_b[i] == 3 ? kept : released).insert(i); }
    else if (age_b[i] < A.players[i].age) retired.push_back(to_player(i));
    if (sa != 3 && state_b[i] == 3) picked.insert(i);
  }
  pes::competition::Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  const auto in = pes::team::youth_intake(youth, retired, pes::team::team_rating(user_ratings), 0, rng, [](uint32_t) { CHECK(!"no star is signed here"); return 0; });
  std::printf("%s: youth %zu, kept %zu of %zu, released %zu of %zu, picks %zu of %zu", before.c_str(), youth.size(), in.keep.size(),
              kept.size(), in.release.size(), released.size(), in.pick.size(), picked.size());
  CHECK(std::set<size_t>(in.keep.begin(), in.keep.end()) == kept && !kept.empty());
  CHECK(std::set<size_t>(in.release.begin(), in.release.end()) == released);
  CHECK(in.pick.size() == picked.size());
  size_t common = 0;
  for (uint32_t id : in.pick) common += picked.count(id);
  std::printf(", picks equal %zu\n", common);
  if (picks_exact) CHECK(common == picked.size());
  else CHECK(common + 10 >= picked.size());  // pre-development ratings: the sampled ranks move a little
  return true;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto rt = pes::platform::read_rating_tables(std::string(data) + "/../PES2021.exe");
  CHECK(rt.complete());
  const std::string p = std::string(priv);
  const bool a = check(p + "/probe42/edit42_7.bin", p + "/probe42/edit42_8.bin", true, rt);
  const bool b = check(p + "/probe47/edit47_11.bin", p + "/probe47/edit47_12.bin", false, rt);
  if (!a && !b) { std::printf("probe 42 and 47 dumps missing: skipped\n"); return 77; }
  return fails ? 1 : 0;
}
