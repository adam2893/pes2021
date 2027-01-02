// Constructor stage K5b (docs/ml-constructor-plan-2026-11-20.md section 18): the regulation table and the national ranking a new Master
// League career holds when its first season build starts, made from the load-time table (K5a, regulation_table.h) by the creation setup
// (Competition_MLSetup_Run 0x141267040, ML branch). Measured against probe 57's dump at the Competition_Season_BuildSeason entry.
//
// The rule, in setup order:
//   1. Selection (Competition_MLSetup_SelectRegulations 0x141264880, mode 0x13/0x14): the load-time records competition::ml_keeps_regulation
//      keeps, by id and type (+0x308 bits 23-28), in table order.
//   2. Competition_MLSetup_BuildEntryTables (0x1412687A0): a record of kind (+0x84) 1, 5 or 6 whose type is a league type (type < 16, bit
//      set in 0xF9C2; Competition_Regulation_IsLeagueType 0x1414CF750) and whose kick-off table row has a key below 0x7B takes that key's
//      entry list (0x141518610 at entry-table mode 0: team ids as id << 14, -1 from 0x40000; key 0x1A appends keys 0xE, 0xD, 0x49 and 0x4A,
//      key 0x1F appends keys 7 and 0x32).
//   3. Competition_MLSetup_MapAllTeams (0x141266AB0, from Competition_MLSetup_BuildTeams 0x14126C640): a record of type 1, 6 or 11
//      (0x1414CF7E0, mask 0x842) keeps its list (the entry list, else the load-time one) and every listed team takes its career handle,
//      id << 14 | team record index; every other record's list is cleared.
//   4. Competition_RegulationTable_RebuildFromList (0x14126F7E0), records in order: a lead record (kind 1 without parent, kind 5 or 6) of type
//      32 is left as it is; any other lead record gets w304 bit 8 (0x1414CA020). A record of type 7, 9 or 16 (0x1414CF460) or 8, 10 or 17
//      (0x1414CF6C0) finds its linked regulation (0x1414CA4C0: itself when of type 6, else the first id of its kick-off row's link list that
//      is already in the new table with type 6); when found, and its type is not in RegulationRules::no_link_types (0x1414CFBC0), it appends
//      that regulation's teams and gets w304 bit 8. Only earlier records are visible: the live table is blank at the RebuildFromList entry
//      (probe 57) and is filled in order.
//   5. The team count (w308 bits 16-22, 0x1414CA080) is the list size.
// National ranking (Competition_Ranking_Build 0x141324D00, second loop, then 0x141322AA0): one entry per national team in record order,
// ordered by strength with the club ranking's comparator and sort (competition::rank_clubs), rank = position + 1.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <utility>
#include <vector>

#include "competition/filing.h"
#include "ml/ml_day.h"
#include "ml/regulation_table.h"

namespace pes::ml {

// Who takes part in each league and cup of a fresh table (BuildEntryTables, then MapAllTeams): the files' entry lists, with the career's handles.
void fill_entry_lists(std::vector<Regulation>& table, const competition::KickoffTable& kickoff, const std::map<int, std::vector<uint32_t>>& entry_keys,
                      const std::map<uint32_t, uint32_t>& handle);

// load: the load-time table (build_regulation_table). entry_keys: entry-table key -> Team.bin ids (the creation's table, K5a).
// handle: Team.bin id -> career handle (build_teams); a listed team without one keeps id << 14.
std::vector<Regulation> build_creation_regulations(const std::vector<Regulation>& load, const competition::KickoffTable& kickoff,
                                                   const std::map<int, std::vector<uint32_t>>& entry_keys,
                                                   const std::map<uint32_t, uint32_t>& handle, const RegulationRules& rules);

// The club records of the team table, in record order. The record index is the handle's low 14 bits, which
// Competition_MLSetup_AllocTeamSlot (0x14126B270) hands out in Competition_MLSetup_MapTeam call order (FINDINGS 2026-11-23):
//   1. Competition_MLSetup_MapAllTeams: the teams of every `setup` record of type 1, 6 or 11, in table and list order (`setup` is
//      build_creation_regulations with no handles, so its lists hold id << 14 and -1).
//   2. Competition_MLSetup_BuildTeams at 0x14126CE00: the extra-team list (Competition_MLSetup_BuildExtraTeamList 0x1412659C0, setup
//      +0x7C = 0x13), the teams of the club keys `extra_keys` (the first 11 of the 16 keys of 0x1428BFAE0) in key and list order. The
//      nation keys 0-4 that follow give the national-team records, which build_teams places after the clubs.
// A team whose base id (id & 0x23FFF, Team_IdFromHandle) is already mapped is skipped; `keep` filters the ids the table can hold.
// Between 1 and 2, BuildTeams at 0x14126C8E3 maps the user club `user_id` (EditData_FindTeamByKind) when no team mapped so far has
// its id (handle & 0xFFFFC000 compared, so the exact id, not the base id): a special-kind user club that no league list holds (probe
// 62h, Original Lineup with a leagueless club: record 480, before the extra-team blocks). 0 = no user club (the default).
// shortcut: the call's GameMode_GetKind == 10 / EditData +0x17893F5 gate, the extra list's skip of the EditData +0x1789468 team and its
// variant ranking (0x1428BFB30) are not ported; none applies to the captured Master League careers.
std::vector<uint32_t> club_record_order(const std::vector<Regulation>& setup, const std::map<int, std::vector<uint32_t>>& entry_keys,
                                        const std::vector<int>& extra_keys, const std::function<bool(uint32_t)>& keep,
                                        uint32_t user_id = 0);

// The World's regulation fields from a table, as platform::load_ml_world reads them from EditData: regs, reg_words, reg_teams, reg2_teams
// and league_keys.
void set_regulation_state(World& w, const std::vector<Regulation>& table);

// nations: (handle, strength) of every national team in team record order. Returns (handle, rank), best first.
std::vector<std::pair<uint32_t, uint32_t>> build_nation_ranking(const std::vector<std::pair<uint32_t, uint32_t>>& nations);

}  // namespace pes::ml
