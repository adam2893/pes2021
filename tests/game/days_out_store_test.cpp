// Days out held once (C26 days-out, session 96). The game keeps a player's days out in one record byte, +0x148 byte 0: the user
// training rules (ML_UserClub_DailyPointsRoll) and the user growth step read it, the injury roll and the daily countdown write it, and
// TransferManager_OnPlayerLeaves / OnContractExpired clear it (FINDINGS session 95). The port holds it in Player::days_out only; f148
// does not carry byte 0. Acceptance criteria, written before the code:
//  1. Loaded injured: EditData with byte +0x148 = 5 on every user-club player loads as days_out 5 with f148 byte 0 clear.
//  2. Injured later: setting days_out = 5 on the same players after a clean load gives the user growth step exactly the result of 1
//     (accumulators and abilities equal), and that result differs from the uninjured run (the training term is dropped).
//  3. player_leaves and contract_expires clear days_out.
// Added before promotion (user decision 2026-12-07, session 96):
//  4. Initial states: the user-club players of the audit start (probe38/edit38_1) and of probe 81 with days out at load are listed
//     (inspection, recorded in the report; not an expectation).
//  5. Onset through the real fatigue roll (run_day from the audit start; fixture forcing: user-club players' stamina set to 0 before
//     each step until a user-club player is injured, at most 400 steps). At onset the user growth step treats him as injured (his
//     training entry differs from the same world with his days out cleared).
//  6. Save mid-injury and resume: a session save taken at onset, loaded and stepped once, equals the unsaved world stepped once
//     (world_state snapshot and his days out).
//  7. Recovery: without forcing, each step lowers his days out by the days passed (floor 0) until 0; then the growth step trains him
//     again (his entry differs from the same world with days out 5).
// Data: probe 81's edit81b_1_in (a non-match day, so no match term), as in user_growth_probe_test.
#include <cstdio>
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/user_growth.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA and PES_PRIVATE needed, skipped\n"); return 77; }
  const pes::ml::MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!t.development.user_growth.loaded || !t.development.season_dev.complete()) { std::printf("tables not loaded\n"); return 1; }
  const auto ein = slurp(std::string(priv) + "/probe81/out/edit81b_1_in.bin");
  if (ein.empty()) { std::printf("missing edit81b_1_in.bin\n"); return 1; }
  constexpr size_t kPlayerSize = 0x17C;  // EditData player records from offset 0 (pc/editdata.cpp)

  const pes::ml::World clean = pes::platform::load_ml_world(ein);
  std::vector<uint32_t> members;
  for (uint32_t i = 0; i < clean.players.size(); ++i)
    if (pes::ml::in_user_club(clean, i) && clean.players[i].days_out == 0) members.push_back(i);
  CHECK(!members.empty());

  // 1. Loaded injured.
  auto poked = ein;
  for (uint32_t i : members) poked[i * kPlayerSize + 0x148] = 5;
  pes::ml::World loaded = pes::platform::load_ml_world(poked);
  for (uint32_t i : members) CHECK(loaded.players[i].days_out == 5 && (loaded.players[i].f148 & 0xFF) == 0);

  // 2. Injured later, against loaded injured and against uninjured.
  pes::ml::World later = clean, fit = clean;
  for (uint32_t i : members) later.players[i].days_out = 5;
  const auto rl = pes::ml::user_growth_step(loaded, t.development, 1);
  const auto rt = pes::ml::user_growth_step(later, t.development, 1);
  const auto rf = pes::ml::user_growth_step(fit, t.development, 1);
  CHECK(rl.issues.empty() && rt.issues.empty() && rf.issues.empty());
  size_t acc_differ_fit = 0;
  for (size_t k = 0; k < later.training.size(); ++k) {
    CHECK(loaded.training[k].acc == later.training[k].acc);
    acc_differ_fit += later.training[k].acc != fit.training[k].acc;
  }
  for (uint32_t i : members) CHECK(loaded.dev[i].f == later.dev[i].f);
  CHECK(acc_differ_fit > 0);

  // 3. Departures clear days out.
  pes::ml::World gone = later;
  pes::ml::player_leaves(gone, members[0], SIZE_MAX, t.development.rating);
  CHECK(gone.players[members[0]].days_out == 0);
  if (members.size() > 1) {
    pes::ml::contract_expires(gone, members[1], SIZE_MAX, t.development.rating);
    CHECK(gone.players[members[1]].days_out == 0);
  }

  // 4. Initial states.
  const auto e38 = slurp(std::string(priv) + "/probe38/edit38_1.bin");
  if (e38.empty()) { std::printf("missing probe38/edit38_1.bin\n"); return 1; }
  pes::ml::World w38 = pes::platform::load_ml_world(e38);
  for (const pes::ml::World* wp : {static_cast<const pes::ml::World*>(&clean), static_cast<const pes::ml::World*>(&w38)}) {
    size_t n = 0, out = 0;
    for (uint32_t i = 0; i < wp->players.size(); ++i)
      if (pes::ml::in_user_club(*wp, i)) {
        ++n;
        if (wp->players[i].days_out) { ++out; std::printf("  initial: %s record %u days out %d, training entry %d\n", wp == &clean ? "probe81" : "probe38",
                                                          i, wp->players[i].days_out, int(pes::ml::find_training_entry(*wp, i) != nullptr)); }
      }
    std::printf("initial %s: %zu user-club players, %zu injured at load\n", wp == &clean ? "probe81 edit81b_1_in" : "probe38 edit38_1 (audit start)", n, out);
  }

  // Growth of one player's training entry on a copy of w, with his days out set to `out`.
  auto entry_after = [&](const pes::ml::World& base, uint32_t idx, int out) {
    pes::ml::World c = base;
    c.players[idx].days_out = out;
    (void)pes::ml::user_growth_step(c, t.development, 1);
    const auto* e = pes::ml::find_training_entry(c, idx);
    return e ? e->acc : decltype(e->acc){};
  };

  // 5. Onset through the real roll.
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  pes::ml::MlOptions opt;
  opt.sim_user_matches = true;
  uint32_t hit = UINT32_MAX;
  int steps = 0;
  for (; steps < 400 && hit == UINT32_MAX; ++steps) {
    for (uint32_t i = 0; i < w38.players.size(); ++i)
      if (pes::ml::in_user_club(w38, i) && w38.players[i].days_out == 0 && pes::ml::find_training_entry(w38, i)) w38.players[i].stamina = 0;
    std::vector<int> before(w38.players.size());
    for (uint32_t i = 0; i < w38.players.size(); ++i) before[i] = w38.players[i].days_out;
    pes::ml::run_day(w38, t, rng, nullptr, opt);
    for (uint32_t i = 0; i < w38.players.size() && hit == UINT32_MAX; ++i)
      if (pes::ml::in_user_club(w38, i) && before[i] == 0 && w38.players[i].days_out > 0 && pes::ml::find_training_entry(w38, i)) hit = i;
  }
  CHECK(hit != UINT32_MAX);
  if (hit != UINT32_MAX) {
    const int onset = w38.players[hit].days_out;
    std::printf("onset after %d steps: record %u, %d days out, date %08x\n", steps, hit, onset, w38.date);
    CHECK(onset >= 7 && onset <= 19);  // Below(13) + 7, minus the days passed after the roll (none: the roll is the step's last change)
    CHECK(entry_after(w38, hit, onset) != entry_after(w38, hit, 0));

    // 6. Save mid-injury and resume.
    const auto bytes = pes::ml::save_session(w38, rng, nullptr);
    pes::ml::WorldSave ld = pes::ml::load_world(bytes);
    CHECK(ld.rng.has_value() && ld.world.players[hit].days_out == onset);
    pes::ml::World a = w38;
    pes::competition::Xorshift128 ra = rng;
    pes::ml::run_day(a, t, ra, nullptr, opt);
    if (ld.rng) {
      pes::ml::run_day(ld.world, t, *ld.rng, nullptr, opt);
      CHECK(world_state::snapshot(a, ra) == world_state::snapshot(ld.world, *ld.rng));
      CHECK(ld.world.players[hit].days_out == a.players[hit].days_out);
    }

    // 7. Recovery.
    int rsteps = 0;
    bool monotone = true;
    while (w38.players[hit].days_out > 0 && rsteps < 60) {
      const int prev = w38.players[hit].days_out;
      pes::ml::DayReport rep;
      pes::ml::run_day(w38, t, rng, &rep, opt);
      monotone = monotone && w38.players[hit].days_out == std::max(0, prev - rep.days_passed);
      ++rsteps;
    }
    CHECK(monotone && w38.players[hit].days_out == 0);
    if (w38.players[hit].days_out == 0 && pes::ml::find_training_entry(w38, hit))
      CHECK(entry_after(w38, hit, 0) != entry_after(w38, hit, 5));
    std::printf("recovered after %d steps, date %08x\n", rsteps, w38.date);
  }

  std::printf("%zu user-club players; training entries changed by the injury: %zu; %s\n", members.size(), acc_differ_fit,
              fails ? "FAILED" : "days_out_store ok");
  return fails ? 1 : 0;
}
