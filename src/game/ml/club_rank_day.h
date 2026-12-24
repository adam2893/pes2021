// The club ranking rebuilt from the season's results, on calendar event 0x20 (26 June and 29 December): ML_DayStep_Outer 0x1413007D0 calls
// 0x1413247E0, which rebuilds the table (0x141322FB0) and then places the user club by a rule of its own (0x1413235A0). Read 2026-12-23.
// Fidelity: see FINDINGS "S1c package B: the club ranking follows the results".
#pragma once
#include <cstdint>
#include <map>

#include "ml/ml_day.h"

namespace pes::ml {

// Points for place `code` in a regulation of `period` (0x141322820 over the table 0x1428E54C0): code 0 winner, 1 losing finalist, 4 losing
// semi-finalist, 12 + position in a league. `division` (row +0x304 >> 30) counts for period 1 only.
int club_ranking_points(int period, int code, int division);

// The points each club of a complete regulation gets, the best of its regulations: cups by winner, finalist and semi-finalists, leagues by
// the first three positions. A league place is listed even when it gives no points: the club's strength then falls back to its base value.
std::map<uint32_t, int> season_ranking_points(const World& w);

// The user club's points (0x141519DE0): league position, national cup and the continental and world competitions. 0 without a user club.
uint32_t user_club_points(const World& w);

// 0x1413247E0: rebuilds World::club_ranking, club_rank_points and club_rank_byte and refreshes Finance's copy of
// the user club's entry, then tells the user the club's rank (msg::kClubRanking). No draws.
void rebuild_club_ranking(World& w);

}  // namespace pes::ml
