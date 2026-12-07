// Days out held once (C26 days-out, session 96). The game keeps a player's days out in one record byte, +0x148 byte 0: the user
// training rules (ML_UserClub_DailyPointsRoll) and the user growth step read it, the injury roll and the daily countdown write it, and
// TransferManager_OnPlayerLeaves / OnContractExpired clear it (FINDINGS session 95). The port holds it in Player::days_out only; f148
// does not carry byte 0. Acceptance criteria, written before the code:
//  1. Loaded injured: EditData with byte +0x148 = 5 on every user-club player loads as days_out 5 with f148 byte 0 clear.
//  2. Injured later: setting days_out = 5 on the same players after a clean load gives the user growth step exactly the result of 1
//     (accumulators and abilities equal), and that result differs from the uninjured run (the training term is dropped).
//  3. player_leaves and contract_expires clear days_out.
// Data: probe 81's edit81b_1_in (a non-match day, so no match term), as in user_growth_probe_test.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/user_growth.h"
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
  if (!t.user_growth.loaded || !t.season_dev.complete()) { std::printf("tables not loaded\n"); return 1; }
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
  const auto rl = pes::ml::user_growth_step(loaded, t, 1);
  const auto rt = pes::ml::user_growth_step(later, t, 1);
  const auto rf = pes::ml::user_growth_step(fit, t, 1);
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
  pes::ml::player_leaves(gone, members[0], SIZE_MAX, t.rating);
  CHECK(gone.players[members[0]].days_out == 0);
  if (members.size() > 1) {
    pes::ml::contract_expires(gone, members[1], SIZE_MAX, t.rating);
    CHECK(gone.players[members[1]].days_out == 0);
  }

  std::printf("%zu user-club players; training entries changed by the injury: %zu; %s\n", members.size(), acc_differ_fit,
              fails ? "FAILED" : "days_out_store ok");
  return fails ? 1 : 0;
}
