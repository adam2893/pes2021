// The career's side of match/match_interface.h: the only place that turns records of the career into a match's setup, and a match's report into records.
#pragma once
#include "match/match_day.h"
#include "match/match_interface.h"
#include "ml/ml_day.h"

namespace pes::ml {

// How many players a side names for this match, eleven and bench (LineupContext_SquadCap 0x1414C9800): the competition's number, 23 in the finals of 4 and 6.
int lineup_cap(const World& w, const Match& m);

// The setup of `m`, one of w.matches, as the career stands. A computer side comes with the eleven the original picks for it (Team_AutoSelectLineup on the
// day of the manager's match), the manager's side as he left it but for injured starters, whom
// it replaces. No draws.
// The number of the ground it is played on.
int match_ground(const World& w, const Match& m);
pes::match::Setup match_setup(const World& w, const DevelopmentTables& t, const Match& m, uint64_t seed);

// The same for a match that belongs to no career: both teams as they stand in `w`, with their own elevens. The rules, the place and the ball are the caller's.
pes::match::Setup friendly_setup(const World& w, const DevelopmentTables& t, uint32_t home, uint32_t away, uint64_t seed);

// What the simulation (match/match_day.h) decided, as a report. `home`, `away`: the teams it was given.
pes::match::Report simulated_report(const pes::match::MatchGoalsOut& out, const Team& home, const Team& away);

// The report of a match that is over; its players only when the record holds them.
pes::match::Report match_report(const Match& m);

// Writes a report into its match: score, elevens and the players' entries. The effects on the career are run_day's, in the original's order.
// Throws std::invalid_argument for a player the career does not have, for more than 17 a side, for a match broken off
// (the original's rule is not read) and for a list of goals that does not add up to the score.
void store_report(const World& w, Match& m, const pes::match::Report& r);

}  // namespace pes::ml
