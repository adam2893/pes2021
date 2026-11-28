// Reads match-sim state from a PC EditData dump (the in-memory ML database, probe captures). The only place that
// knows the PC memory layout of teams, players, formations, regulations and match records.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

#include "competition/match_sim.h"
#include "match/match_day.h"
#include "ml/ml_day.h"
#include "scout/club_pass.h"
#include "scout/player_search.h"
#include "team/dev_sample.h"
#include "team/weekly_roll.h"

namespace pes::platform {

// Team by handle (team record index = handle low 14 bits): roster players (Player_GetField values, condition,
// stamina, availability, post-match flag), formation positions and slot map, CPU flag, post-match count.
pes::match::SimTeam load_sim_team(const std::vector<uint8_t>& edit, uint32_t handle);

// Knockout rules of the match record at `match_offset` (leg, extra time, penalties, away goals from the
// regulation's +0x304; first-leg goals from the previous match record).
pes::competition::TieRules load_tie_rules(const std::vector<uint8_t>& edit, size_t match_offset);

// Teams in record order for the weekly young-player roll (skip flags, user club, roster age / XI / availability).
std::vector<pes::team::RollTeam> load_roll_teams(const std::vector<uint8_t>& edit);

// All player records as development-sample inputs (the user club's players flagged).
std::vector<pes::team::DevSamplePlayer> load_dev_players(const std::vector<uint8_t>& edit);

// The whole Master League state the day driver uses: teams (roster, formation, flags), players (dev-sample inputs
// plus condition, stamina, days out, age), dated match records in record order, today's date and day word.
pes::ml::World load_ml_world(const std::vector<uint8_t>& edit);
// The team-record fields the CPU player search reads (scout/player_search.h), one per team record. Static career data, kept out of ml::Team
// so the state snapshot (world_state.h) and its approved baselines are unchanged.
std::vector<pes::scout::TeamSearchFields> load_team_search_fields(const std::vector<uint8_t>& edit);
// The club pass's other inputs from a dump (scout/club_pass.h): per player record the stored wage (+0x170) and value (+0x174); the ML
// year's month (+0x1789470), the season start (+0x1789474) and the August-start flag (+0x1795D25).
pes::scout::ClubPassInput load_club_pass_input(const std::vector<uint8_t>& edit);

// Today's date word of a dump (the next dump's value is the stop date of a span).
uint32_t load_ml_date(const std::vector<uint8_t>& edit);

}  // namespace pes::platform
