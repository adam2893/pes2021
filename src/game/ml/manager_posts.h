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
struct DevelopmentTables;
struct MlTables;

// The coach `coach` has just moved from team `from` to team `to` (either may be invalid) on `date`: when he is the manager, his career follows.
// Draws for a club only: the training entries of its players and the four search layers of the computer agents.
void manager_moved(World& w, const MlTables& t, uint16_t coach, uint32_t to, uint32_t from, uint32_t date, pes::competition::Xorshift128& rng,
                   std::vector<std::string>* issues = nullptr);

// Whether a coach record is the manager's, and whether it is the one he has as national coach.
bool is_manager(const World& w, uint16_t coach);
bool is_national_manager(const World& w, uint16_t coach);

// His club dismisses him (0x141589B10, the effect of the scenes scene_dismisses names): he keeps the club on paper and loses a national team at once,
// whose new coach is drawn (one draw). The club plays on without him: no scenes, no matches of his, no scouts, no days to stop at but the last ones on
// which he can take a post. The next club ends it.
void dismiss_manager(World& w, const DevelopmentTables& t, pes::competition::Xorshift128& rng);

// Today is a day on which a dismissed manager must have chosen a club that offers him a post (calendar events 24 and 25; menu step 0x140B85170): the
// game does not go on without. Without an offer his career is over.
bool must_choose_club(const World& w);

// His match of today, for the club or the national team, is played (ML_UserMatch_PostFlow): World::Job::last_match, and with `count` also counted in the
// row of the post he had it in (first part of MLObjectives_UserMatchPost 0x14132E2A0). Nothing without one, or when he is dismissed.
void manager_match_played(World& w, bool count);

// What a day step does to World::Job, in its order.
// The step begins: a post taken before it is no longer new (still set on 1 July: captured set at that stop, and without its effects in the step after it).
void manager_step_begins(World& w);
// The manager goes on from a stop (0x1412FD300): his last match is forgotten; a stop the game passes by itself keeps it.
void manager_goes_on(World& w);
// The new day is there (0x140FCD130): a new entry of his history on 1 July, and on the day he has another club than the last entry names.
void manager_day_reached(World& w);
// The stop of the new day is reached (MLScene_ProceedStatus); 1 July's stop comes another way.
void manager_stop_reached(World& w);

}  // namespace pes::ml
