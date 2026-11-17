// Transfer fees and CPU club budgets for the behavioural transfer model (Track C). Units are 100 EUR, the game's budget unit.
//
// What the game does (probable; FINDINGS 2026-11-17 "fees and club money"): nothing. The money state of Master League is one block for the user's
// club (transfer budget, wage budget, pending items); the team records hold no money field (no team-record word moves with deals, probe 42 8 July to
// 8 August), the deal executors call no finance code, and the money messages write the user's block only. So the game's CPU clubs buy and sell
// without a fee and without a budget. Everything below is OURS (fidelity level 3, behavioural): a fee and a budget make the model's buyers
// choose by price, the way a club's money would, without moving the deal counts the dumps show.
//
// Game-shaped pieces (probable, only as a scale): the user's transfer budget is 11 to 26 percent of the user's wage budget, and its monthly rise is
// 0.92 percent of the squad's wages (ml/finance.h player_monthly_income, confirmed for the user: 4 of 4 months). The model gives each CPU club the same
// share of its own wage bill.
// The fee curve is fitted to the game's market-value field (guess, units unknown but 100 EUR is consistent with the user's budgets): median of the
// non-zero values of club players by rating, 17,289 records of probe 42 (the field is 0 for 40 percent of club players and never changes with a move).
//
// Interface the transfer model calls: deal_fee, can_afford, apply_fee, ensure_budgets, season_refresh. An exact version replaces this file.
#pragma once
#include <cstdint>
#include "transfer/transfer_model.h"

namespace pes::transfer {

// Market value of a player of this rating and age (ours, fitted: see above). Age 30 and under: the rating curve; older: -12 percent a year, at least 30 percent.
int64_t market_value(int rating, int age);
// The fee the buyer pays: the market value for a permanent deal, nothing for loans, free signings and regens.
int64_t deal_fee(const Player& p, DealKind kind);
// Annual income of a club: a monthly 0.92 percent of the squad's wages, twelve times, not under kMinAnnualIncome.
int64_t annual_income(const Club& c);
bool can_afford(const Club& buyer, int64_t fee);
// Moves the fee from the buyer to the seller (the seller's budget stays under its cap).
void apply_fee(Club& seller, Club& buyer, int64_t fee);
// Gives a club that has no budget yet 1.5 years of income (the user's was 1.6 in July 2021). No effect unless w.use_budgets.
void ensure_budgets(World& w);
// 1 July: every club receives a year of income; a budget is capped at two years of income (money above it is lost, the model's only sink).
void season_refresh(World& w);

}  // namespace pes::transfer
