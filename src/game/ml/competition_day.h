// The day of the modes League and Cup (ml/competition_mode.h): the same driver as a career's day (ML_DayDriver 0x141304810, ML_DayStep_Outer 0x1413007D0)
// without what belongs to a career: no transfers, contracts, money, development, morale, messages, objectives or scenes.
#pragma once
#include <cstdint>

#include "ml/career.h"
#include "ml/ml_day.h"

namespace pes::ml {

// What a date is to the mode (Calendar_TransferWindowStatus 0x14150D990): 0 nothing, 1 it is worked through, 2 the mode stops and shows its menu.
int competition_day_status(const World& w, const CompetitionTables& t, uint32_t date);
// Every competition that has its teams is played to the end (0x141546960): a cup is over, a league waits for the next season.
bool competitions_complete(const World& w);
// A cup is over: nothing comes after today.
bool cup_over(const World& w);
// A match of this regulation with a person's team is still to be played on this day: its results and table wait for the last of them (0x1415481B0).
bool person_plays_on(const World& w, int reg, uint32_t day);

// One step: today's matches, what follows from them, and on to the next date that is anything. Nothing happens once a cup is over.
void run_competition_day(World& w, const MlTables& t, pes::competition::Xorshift128& rng, DayReport& report, const MlOptions& opt = {});

// On to the next stop, at the latest to `until`, as career_next: a match that fails or whose report is refused comes out as an exception, and everything
// stands as before the call. Of several people's matches on one day each call with a play_match plays one.
RunReport competition_next(Career& c, const MlTables& t, uint32_t until, const RunObserver& observe = {});

}  // namespace pes::ml
