// Rating-drift metrics of a Master League world, measured the same way for the game's dumps (src/tools/rating_drift.cpp) and for the model
// (tests/game/ml_audit_test.cpp), so the player population can be compared (Track C; docs/ml-audit-2026-11-16.md). Aggregates only; not game code.
// "Rating" is the registered-position player rating of pes::team::player_rating (the one the transfer model and the team rating use).
#pragma once
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml::rating_metrics {

using Rows = std::vector<std::pair<std::string, double>>;

// Club players (rostered at a club; `active` limits the clubs to those handles, null = every club team with players):
//   pop.{n, rating_mean, rating_p50, age_mean}; band.<16_18|19_21|22_24|25_28|29_31|32p>.{n, rating_mean, rating_p50};
//   age22_28.{n, rating_mean, rating_p50}; xi.{n, rating_mean, rating_p50, age_mean}: each club's starting eleven by Team_AutoSelectLineup
//   (match_day.h auto_lineup, every player available) on the club's formation.
Rows population(const World& w, const DevelopmentTables& t, const std::set<uint32_t>* active = nullptr);

// The registered-position rating of record idx (pes::team::player_rating).
int rating(const World& w, uint32_t idx, const DevelopmentTables& t);

// Records the switch reset to a new age-16 player: age 16 in `after`, 17 or more in `before` (a retiree's record, replaced in place).
std::vector<uint32_t> reset_records(const World& before, const World& after);

// The 30 June -> 1 July step. retire.*: the reset records' rating before the reset ({n, rating_mean, rating_p50, age_mean}, split `.club` for
// those rostered at a club in `before` and `.free`); regen.*: the same records after ({n, rating_mean, rating_p50}, `.club` / `.free` by
// roster in `after`); dev.a<age>.{n, mean_delta, p50_delta} the rating change of the other present club players (rostered in `before`),
// by their age in `before`, and dev.all.{n, mean_delta}; flagged.n: club players with +0x13C bit 26 set in `before`.
Rows switch_flow(const World& before, const World& after, const DevelopmentTables& t);

// Rating change from `a` to `b` of records `idx` (n, rating_a_mean, rating_b_mean, delta_mean, delta_p50), records that are reset
// between the two (age fell) excluded, by age in `a` (a<age>.{n, mean_delta}) when `by_age`.
Rows cohort_change(const World& a, const World& b, const std::vector<uint32_t>& idx, const DevelopmentTables& t, bool by_age);

// Record indices of the club players of `w` (rostered at a club, first club that holds him; `active` as in population).
std::vector<uint32_t> club_players(const World& w, const std::set<uint32_t>* active = nullptr);

void print(const std::string& label, const Rows& rows);
double get(const Rows& rows, const std::string& key, double missing = 0);

}  // namespace pes::ml::rating_metrics
