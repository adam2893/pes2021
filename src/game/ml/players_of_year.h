#pragma once
// The players of the year of the World, UEFA, CONMEBOL and AFC (EditData +0x1824478, records of 0x17D8 bytes): mode::offline::SpecialTitleSet* of
// EventSpecialTitleListener, run by EventCompeResultListener after the season awards of every day (0x140FC6CB0).
// Read by the star players' value and wage (ml/awards.h star_terms), the season objective of id 40 and the scenes 196 to 199.
// fidelity: read from the Windows binary; one helper (0x140FC7150) from the PS4 twin of the driver only. Compared with the original code under
// emulation (src/tools/oracle/spec_players_of_year.py) and with the captured lists (tests/game/players_of_year_test.cpp).
// Not kept: the coach of the year (0x140FD87D0 and following: the World has no coach records) and what 0x140FCC9E0 and 0x141329B90 note in the
// user's squad history, development diary and player table (only shown by screens; S1D-9).

#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

using YearCandidate = World::PlayerOfYear::Candidate;

// The World's candidates on w.date, worst first (0x140FD72C0): by rating, the award of the player's league and his matches since 1 September.
std::vector<YearCandidate> world_candidates(const World& w, const MlTables& t);

// The step of the day being finished, after awards_day. Draws: a Below(2) for each pair of candidates level on points that a sort meets.
void players_of_year_day(World& w, const MlTables& t, pes::competition::Xorshift128& rng);

// The part of Finance_Player_StarTerms (0x141568D00) for the players of the year, in hundredths: 30 for the World's, 15 for each other.
int player_of_year_terms(const World& w, uint32_t player);

}  // namespace pes::ml
