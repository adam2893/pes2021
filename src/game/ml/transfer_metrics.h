// Aggregate transfer metrics of two Master League worlds (the game's dumps or the model's own state), measured the same way for both so the CPU
// transfer model can be compared with the game (Track C; docs/transfer-model-metrics.md). Counts and distributions only; no names. Not game code.
#pragma once
#include <string>
#include <utility>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml::transfer_metrics {

using Rows = std::vector<std::pair<std::string, double>>;

// What changed between `a` and `b` (the same lineage: record index = player). Club = a team that plays as a club (is_club_team).
//   perm / new_loan / loan_return / free_signing / release / reset (a record reset to a younger age: a retiree's regen, not a move);
//   per kind: age bands, buyer tier, player rating minus the buyer's team rating (p10, p50, p90), buyer minus seller team rating (p50);
//   buyers / sellers: distinct clubs.
Rows moves(const World& a, const World& b, const DevelopmentTables& t);

// State of one world: squad sizes of the clubs that have a match record, rostered and free players, the free pool's ages, loans (and overdue
// ones), and how many clubs hold fewer than the search's per-position minimums (squad_quota.h).
Rows profile(const World& w, const DevelopmentTables& t);

// The free pool's young end (A7 item 3 accounting, diagnostic): pool records by age year (16 to 20) and +0x13C state, rating
// percentiles per age band, the clubs' team ratings (p10 / p50 / p90) and how many pool records rate at least a given club percentile
// minus 3 (the search's average window is +-3 around the club's plan average; the team rating is a proxy for it, guess).
Rows pool_detail(const World& w, const MlTables& t);
// The CPU search index (World::agents.index) as the free pool sees it (A7 item 3, diagnostic): per pool band (u21 / 21p) and state,
// records with no entry, with an entry whose flags are 0 (dropped by Refresh or handed out), and with a live entry whose bucket (the
// 0xD rating at the last rebuild) differs from today's 0xD rating by more than 3 (a record reset after the rebuild). Empty when the
// index is not built.
Rows index_detail(const World& w, const DevelopmentTables& t);
void print(const std::string& label, const Rows& rows, bool one_line = false);
double get(const Rows& rows, const std::string& key, double missing = 0);

}  // namespace pes::ml::transfer_metrics
