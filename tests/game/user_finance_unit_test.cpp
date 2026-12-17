// A7 path E, step 3 (docs/a7-path-e-criteria-2026-12-09.md): the finance writers UserFinance_CommitAnswer uses. No game data.
// These pin the port's static reading (session 104/105, probable); they do not verify the game.
//  - pending signings: first free of 34 (player id 0 = free), no duplicate check, full -> refused with no change;
//  - transfer budget: amount clamped to +-99,999,999, budget an int32 sum (not clamped at 99,999,999);
//  - last fee: a set of the clamped value; wage commitment: the clamped total;
//  - ledger: only with the user club on one side; amount negated when the user buys; kind order 8 > 2 > 5 > kind; first free of 100,
//    full -> dropped; a freed hole is reused before the end;
//  - snapshot: no "user_ledger" component until a field is set (the gate hashes of runs without user deals are unchanged);
//  - save v19 round trip keeps the fields;
//  - career creation clears them (session 106).
#include <cstdio>
#include <string>
#include <vector>

#include "ml/creation_job.h"
#include "ml/finance.h"
#include "ml/ml_day.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "scout/search_layers.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static uint64_t ref(uint32_t idx, uint32_t id) { return uint64_t(idx) | uint64_t(id) << 32; }
static bool has_comp(const World& w, const std::string& name) {
  pes::competition::Xorshift128 rng;
  for (const auto& [n, h] : world_state::snapshot(w, rng)) if (n == name) return true;
  return false;
}

int main() {
  constexpr uint32_t kUser = 0x19C00A, kCpu = 0x1FC1E7, kOther = 0x4000;
  {  // settings audit (session 131): every starting-budget level (byte +0x1789487) scales the incomes by (level + 1) / 3
    const int32_t prize[5] = {2500, 5000, 7500, 10000, 12500}, bonus[5] = {5000, 10000, 15000, 20000, 25000};
    for (int l = 0; l < 5; ++l) {
      CHECK(prize_payout(30000, false, 0, 1, l) == prize[l]);
      CHECK(match_bonus(30000, false, 0, 1, l) == bonus[l]);
    }
    CHECK(player_step_income(12000000, 0, 0) < player_step_income(12000000, 0, 2) && player_step_income(12000000, 0, 2) < player_step_income(12000000, 0, 4));
  }
  {  // settings audit: every COM transfer frequency (byte +0x1789485) picks its batch size, row byte 2 + frequency (0x1427FA4B8)
    SearchLayerTables t;
    t.rows[1] = {0, 0, 3, 4, 5, 6, 7};
    for (uint8_t d = 0; d < 5; ++d) {
      SearchLayer L;
      L.layer = 1;
      for (uint32_t c = 0; c < 20; ++c) L.clubs.push_back(c);
      pes::competition::Xorshift128 rng;
      CHECK(pes::scout::next_club_batch(L, t, d, rng).clubs.size() == size_t(3 + d));
    }
  }
  {  // pending signings
    World w;
    for (uint32_t i = 0; i < 34; ++i) CHECK(pending_signing_add(w, ref(i, 100 + i), 1000));
    CHECK(w.finance.pending.size() == 34);
    CHECK(!pending_signing_add(w, ref(50, 500), 7));  // full: dropped
    CHECK(w.finance.pending.size() == 34 && w.finance.pending[33].ref == ref(33, 133));
    w.finance.pending[5].ref = 0xFFFF;                // id 0: free
    CHECK(pending_signing_add(w, ref(1, 101), 9));    // no duplicate check: the same ref again takes the hole
    CHECK(w.finance.pending[5].ref == ref(1, 101) && w.finance.pending[5].amount == 9);
  }
  {  // transfer budget, last fee, wage commitment
    World w;
    w.finance.transfer = 1000;
    add_transfer_budget(w, -5000);
    CHECK(w.finance.transfer == -4000);               // no funds check: negative
    w.finance.transfer = -99999999;
    add_transfer_budget(w, -150000000);               // amount clamped to -99,999,999; the sum is not clamped there
    CHECK(w.finance.transfer == -199999998);
    w.finance.transfer = INT32_MIN + 10;
    add_transfer_budget(w, -100);
    CHECK(w.finance.transfer == INT32_MIN);           // int32 saturation (the port's existing budget convention)
    set_last_fee(w, -120000000);
    CHECK(w.finance.last_fee == -99999999);
    set_last_fee(w, 5);
    CHECK(w.finance.last_fee == 5);                   // a set, not an add
    add_wage_commitment(w, 99999990);
    add_wage_commitment(w, 20);
    CHECK(w.finance.wage_commit == 99999999);
    add_wage_commitment(w, -99999999);
    CHECK(w.finance.wage_commit == 0);
  }
  {  // ledger
    World w;
    w.manager_club = kUser;
    CHECK(!ledger_append(w, ref(1, 11), kCpu, kOther, 500, 1, false));   // the user club on neither side
    CHECK(w.finance.ledger.empty());
    CHECK(ledger_append(w, ref(1, 11), kCpu, kUser, 500, 1, false));
    CHECK(w.finance.ledger[0].amount == -500 && w.finance.ledger[0].kind == 1);
    CHECK(ledger_append(w, ref(2, 12), kCpu, kUser, 500, 2, false));
    CHECK(w.finance.ledger[1].kind == 2);                                // loan
    CHECK(ledger_append(w, ref(3, 13), kUser, kCpu, 700, 1, false));
    CHECK(w.finance.ledger[2].amount == 700 && w.finance.ledger[2].kind == 5);  // user seller
    CHECK(ledger_append(w, ref(4, 14), kUser, kCpu, 700, 2, true));
    CHECK(w.finance.ledger[3].kind == 8);                                // exchange beats loan
    CHECK(ledger_append(w, ref(5, 15), kUser, kCpu, 700, 2, false));
    CHECK(w.finance.ledger[4].kind == 2);                                // loan beats user seller
    while (w.finance.ledger.size() < 100) CHECK(ledger_append(w, ref(9, 19), kCpu, kUser, 1, 1, false));
    CHECK(!ledger_append(w, ref(6, 16), kCpu, kUser, 1, 1, false));      // full: dropped
    w.finance.ledger[7].ref = 0xFFFF;
    CHECK(ledger_append(w, ref(6, 16), kCpu, kUser, 3, 1, false));
    CHECK(w.finance.ledger[7].ref == ref(6, 16) && w.finance.ledger.size() == 100);
  }
  {  // snapshot component and save round trip
    World w;
    CHECK(!has_comp(w, "user_ledger"));
    w.manager_club = kUser;
    set_last_fee(w, -338470);
    CHECK(has_comp(w, "user_ledger"));
    add_wage_commitment(w, -2000);
    ledger_append(w, ref(0x36E7, 0x1FBA9), kCpu, kUser, 338470, 1, false);
    const WorldSave back = load_world(save_career(w));
    CHECK(back.world.finance.last_fee == -338470 && back.world.finance.wage_commit == -2000);
    CHECK(back.world.finance.ledger.size() == 1 && back.world.finance.ledger[0].ref == ref(0x36E7, 0x1FBA9));
    CHECK(back.world.finance.ledger[0].amount == -338470 && back.world.finance.ledger[0].kind == 1);
  }
  {  // career creation (Finance_ClearClubBlock): last fee, wage commitment, ledger and pending signings cleared
    World w;
    w.manager_club = kUser;
    set_last_fee(w, -5);
    add_wage_commitment(w, 7);
    ledger_append(w, ref(1, 11), kCpu, kUser, 500, 1, false);
    for (uint32_t i = 0; i < 34; ++i) w.finance.pending.push_back({});
    pending_signing_add(w, ref(2, 12), 900);
    reset_club_finance(w.finance, CreationJob{}, 0x1D0807E6);
    CHECK(w.finance.last_fee == 0 && w.finance.wage_commit == 0 && w.finance.ledger.empty());
    CHECK(w.finance.pending.size() == 34 && w.finance.pending[0].ref == 0xFFFF && w.finance.pending[0].amount == 0);
    CHECK(!has_comp(w, "user_ledger"));
  }
  std::printf("%s (%d failures)\n", fails ? "FAILED" : "ok", fails);
  return fails ? 1 : 0;
}
