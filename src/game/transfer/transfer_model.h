// Approximate behaviour model of Master League CPU transfers (Track C). NOT a port of game code: a seeded generator
// whose output statistics match probe 42 (tests/behaviour/competition/transfers_run42_2026-11-07.txt, FINDINGS.md
// "a behaviour model of CPU transfers from probe 42"). fidelity: approximate; confidence: probable as parameters.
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
};

struct Club {
  uint32_t id = 0;
  int rating = 0;            // team rating
  std::vector<Player> squad;
};

struct World {
  std::vector<Club> clubs;
  std::vector<Player> regens;   // retirees' regens waiting for a club on the switch day
  std::vector<Player> pool;     // free agents (no club, not the youth pool, not retiring): free signings come from here, never from a made-up record
  uint32_t next_player_id = 1;  // unused since free signings take a pool record; kept for the test's synthetic worlds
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
};

// Switch day (probe day 180): places every waiting regen, plus about 28 permanent moves and 6 loans.
std::vector<Deal> run_switch_day(World& w, competition::Xorshift128& rng);
// The 1 January step (probe 45 dump 20 -> edit45_se8): 16 permanent moves and 7 loans. (The 500 club changes of that step are 477 loan returns, which
// ml_day.cpp does, and 23 deals; the earlier "493 permanent moves" counted the returns.)
std::vector<Deal> run_winter_day(World& w, competition::Xorshift128& rng);
// Preseason day 181..211 (day_index is the probe day number): per-day counts of perm, loan and free deals.
std::vector<Deal> run_preseason_day(World& w, int day_index, competition::Xorshift128& rng);

}  // namespace pes::transfer
