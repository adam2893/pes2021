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
#include "scout/scout_step.h"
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

// The scout component's records (0x1E4 bytes each, probe 66's dumps) and the EditData tables its step reads beyond the World: the country
// records' regions (+0x1843F20, count +0x184B5E0, 0x4C bytes, id = word +0x48 & 0x1FF, region = bits 22..24). The 34 pending signings
// (+0x16F0764) are World::finance.pending (load_ml_world). `filter_rows` is read from the exe (exe_tables.h).
pes::scout::ScoutRecord load_scout_record(const uint8_t* bytes);
void store_scout_record(const pes::scout::ScoutRecord& rec, uint8_t* bytes);
pes::scout::ScoutTables load_scout_edit_tables(const std::vector<uint8_t>& edit);
// The component's block as a probe dumps it (poi(component +0xA48), 0x92C bytes): the three records, then the tracked table at +0x5AC.
// Throws on a short buffer.
pes::scout::ScoutBlock load_scout_block(const std::vector<uint8_t>& block);

// Today's date word of a dump (the next dump's value is the stop date of a span).
uint32_t load_ml_date(const std::vector<uint8_t>& edit);

}  // namespace pes::platform
