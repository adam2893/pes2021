// The manager takes, keeps or leaves a post: a club, and beside it a national team.
//
// The move itself is a coach's move (ml/coaches.h). When the coach is the manager, EventContractListener_ManagerJoins (0x140FB9470) follows at once and
// sets up everything that belongs to the manager and not to the club: money, training, talks, scouts, the youth list, objectives, scenes, followers and
// the computer agents' search. Nothing of the old club's stays with him but deals that were agreed already; the old club is a computer club from then on.
// A national post is kept beside the club and changes only its own row and team.
//
// Read 2026-12-25 (IDA; FINDINGS "S1e package E"). Verified against the original's own code, run in the emulator on a captured career's 30 June 2022
// (Liverpool to Benfica), and against the capture after it (tests/game/manager_posts_test.cpp).
// Not held, so not reset here: the 40-slot player table, 80 development entries, the squad history, the news digest and the handle set of the club.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"

namespace pes::ml {

struct World;
struct MlTables;
struct ObjectiveMatch;

// The coach `coach` has just moved from team `from` to team `to` (either may be invalid) on `date`: when he is the manager, his career follows.
// Draws for a club only: the training entries of its players and the four search layers of the computer agents.
void manager_moved(World& w, const MlTables& t, uint16_t coach, uint32_t to, uint32_t from, uint32_t date, pes::competition::Xorshift128& rng,
                   std::vector<std::string>* issues = nullptr);

// Whether a coach record is the manager's, and whether it is the one he has as national coach.
bool is_manager(const World& w, uint16_t coach);
bool is_national_manager(const World& w, uint16_t coach);

// His match of the day is played: counted in the row of the post he had it in (first part of MLObjectives_UserMatchPost 0x14132E2A0).
void count_manager_match(World& w, const ObjectiveMatch& match);

}  // namespace pes::ml
