#pragma once
// What the players' popularity (Player::f13c, 0 to 3000) gains on fixed days of the calendar: ML_FameAwards_OnEvent (0x141320710), run by ML_DayDriver
// just before the daily settlement. No draws. Read by the club's fans, the values and wages, the development and the transfers. The other source, one
// point for each match played, is in ml_day.cpp.
// fidelity: read from the Windows binary; compared with the original code under emulation (src/tools/oracle/spec_popularity.py) and with every player of
// the captures around the days (tests/game/popularity_awards_test.cpp).
// Not here, because the game never gets there: the clause for competition 61 (in no captured career), and the +10 for the last eleven of the month
// (0x14131F6C0). That one asks for an eleven made in the month of the last stop, on a day that has just stored a stop in the next month; two captures
// cross such a day (15 September 2022, 1 January 2024) and no player of the eleven gains.

#include "ml/ml_day.h"

namespace pes::ml {

void add_popularity(Player& p, int n);  // Player_AddFame (0x141508630)

// The awards of the day w.date, after the day's competition awards and players of the year.
void popularity_awards_day(World& w, const CompetitionTables& t);

}  // namespace pes::ml
