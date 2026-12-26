// The two sides that only play yearly exhibition matches of the manager's club. They hold no players of their own: a squad of 23 is picked for the
// match and its players stay at their clubs. No draws.
//   The Old Boys (team 4971), regulation 103: players who end their career, picked on the day the winter window ends and again before the match.
//   The World Selection (team 5129), regulation 108: the best players of the world, picked on calendar event 0x37; event 0x36 empties the squad.
#pragma once
#include "ml/ml_day.h"

namespace pes::ml {

inline constexpr uint32_t kOldBoys = 4971, kWorldSelection = 5129;  // team ids

// 0x1415724E0. In record order the players who are not in the manager's squad and either belong to a club of the same zone as his (icc_eligible) or are
// free with state 1 or 2: all with the retirement flag, and of the others the first ones up to 23 in all. The most famous first (Player_ClassCapped), they
// take the formation's eleven positions, the same eleven again and a goalkeeper's place, each position the first who can play there; whoever is next
// takes a place left empty.
void pick_old_boys(World& w, const MlTables& t, Team& team);

// 0x141573090. Every player free that day (state below 3 or above 6, not injured), without those of the manager's club and of the winner of regulation 1.
// The best left at each position takes the place: the formation's eleven positions, each position it has not, then each of its positions once more.
// With three or more centre forwards and wingers among the best eleven the side plays the formation seen in every capture (two wide forwards).
// False: fewer, and the original's other formation is not known; the side then keeps the one it has.
bool pick_world_selection(World& w, const DevelopmentTables& t, Team& team);

// The places of the day step where the original picks and empties the two squads. `issues`: what was not decidable.
void old_boys_day(World& w, const MlTables& t);  // w.date is the winter window's last day (ML_DayDriver, after ML_Finance_DailyUpdate)
void exhibition_sides_day(World& w, const DevelopmentTables& t, uint32_t date, std::vector<std::string>* issues = nullptr);  // the step reaches `date` (ML_DayStep_Outer)
// Before the manager's match `m` (ML_UserMatch_Prepare 0x1415251E0): the Old Boys anew. The World Selection only when it has no squad, which happens in a
// career saved after its day by a version without this rule.
void exhibition_side_match(World& w, const MlTables& t, const Match& m, std::vector<std::string>* issues = nullptr);
void exhibition_sides_leave(World& w);  // after the day's matches: the Old Boys who played the manager's club leave (ML_UserMatch_PostFlow 0x1412FD680)

}  // namespace pes::ml
