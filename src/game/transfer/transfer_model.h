// Behavioural model of Master League CPU transfers (Track C). NOT a port of game code: a seeded generator whose output matches the game's observed
// distributions (docs/transfer-model-metrics.md; probes 42, 43, 45 to 49; tests/behaviour/competition/transfers_run42_2026-11-07.txt) and whose squads
// follow the rules the game's player search works to (squad_need.h). fidelity: behavioural; confidence: probable as parameters.
//
// The interface is what an exact reconstruction would keep: a plain-data World (clubs with squads and tiers, the free pool, the season's year) goes in,
// a list of Deals comes out, one call per window day (run_switch_day, run_preseason_day for days 181 to 242, run_winter_day, run_winter_window_day).
// ml_day.cpp builds the World from the game state and applies the Deals; the search, the negotiation and the fees can replace this file.
#pragma once
#include <cstdint>
#include <vector>
#include "competition/league_order.h"

namespace pes::transfer {

enum ListFlag : int { kTransferListed = 2, kLoanListed = 4 };
enum class DealKind { Regen, Free, Perm, Loan };

struct Player {
  uint32_t id = 0;
  int rating = 0;
  int age = 0;
  int listed = 0;            // ListFlag bits
  int contract_end_year = 0;
  int group = 0;             // PosGroup of the registered position (squad_need.h)
  bool on_loan = false;      // loaned in: his club does not own him and the game never moves him (0 of 3,000 moves in probes 42, 43, 47 to 49 were a loaned player)
  int wage = 0;              // annual wage, units of 100 EUR; only read by club_money.h (the wage bill that sets a club's income)
  // The game's player search does not hand him out (session 132): a player of a deal in TransferManager's queue or of the user's offer table
  // (ml::queued_deal_players, ml::offer_table_players). Never picked, like on_loan; he still counts in his club's squad. fidelity:
  // behavioural (the search applies the queue at its rebuild and the offer table as marks lasting until the next rebuild; the model has
  // no index and reads both on the day).
  bool search_excluded = false;
};

struct Club {
  uint32_t id = 0;
  int rating = 0;            // team rating
  int tier = 0;              // club tier (team +0x63C bits 5..8): sets the squad size the club works to and how often it buys
  std::vector<Player> squad;
  int loaned_out = 0;        // players the club owns who are on loan at another club: they count against the 40-player limit with the squad
                             // (game dumps, 123 day pairs: roster plus loaned out never exceeds 40, and no club at that total signs a player)
  int64_t budget = -1;       // transfer budget, units of 100 EUR (club_money.h; -1 = not set yet, ensure_budgets fills it). Used only when World::use_budgets
};

struct World {
  std::vector<Club> clubs;
  std::vector<Player> regens;   // retirees' regens waiting for a club on the switch day
  std::vector<Player> pool;     // free agents (no club, not the youth pool, not retiring): free signings come from here, never from a made-up record
  uint32_t next_player_id = 1;  // unused since free signings take a pool record; kept for the test's synthetic worlds
  bool use_budgets = false;     // club_money.h rules: buyers must afford a permanent deal's fee. Off for the synthetic worlds of the unit tests
  int season_year = 2021;       // calendar year the season started in (July); contract and loan end years count from it
};

struct Deal {
  uint32_t player = 0;
  int64_t from = -1;            // club id, -1 for none (regen, free); a free signing's player is a record of World::pool
  uint32_t to = 0;
  DealKind kind = DealKind::Perm;
  int contract_end_year = 0;
  int loan_end_yyyymm = 0;      // 0 unless a loan
  int listed_before = 0;        // the player's ListFlag bits before the deal
  int64_t fee = 0;              // units of 100 EUR paid by `to` to `from` (club_money.h; 0 unless a permanent deal with World::use_budgets). The game's CPU deals move no money
};

// Switch day (probe day 180): places every waiting regen, plus about 28 permanent moves and 6 loans.
std::vector<Deal> run_switch_day(World& w, competition::Xorshift128& rng);
// The 1 January step: about 15 permanent moves, 6 loans and 15 free signings (probes 45 and 51); the other changes of that step are loan returns, the winter leavers'
// retirement and the regens' placement, which ml_day.cpp does.
std::vector<Deal> run_winter_day(World& w, competition::Xorshift128& rng);
// The winter window, one call per day 2 to 31 January (probe 51: 8 to 32 deals a day, 244 permanent, 205 loans, 72 free signings in all; nothing after 31 January).
std::vector<Deal> run_winter_window_day(World& w, int january_day, competition::Xorshift128& rng);
// Window day 181..242 (day_index is the probe day number: 1 July is 181, 31 August 242): per-day counts of perm, loan and free deals, July from probe 42,
// August from probe 43; clubs under their squad rules sign free agents first.
std::vector<Deal> run_preseason_day(World& w, int day_index, competition::Xorshift128& rng);

}  // namespace pes::transfer
