// Regulation rules shared by the Master League builds: the fields of the regulation words, the league and first-league period sets,
// and the queries the game answers from them (first league of a club, confederation group, calendar zone).
// One implementation each; the season builds, the creation entrants, the career population and the contract remap use these.
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

const World::RegWords* reg_of(const World& w, int reg);  // nullptr when the regulation has no words

int period_of(const World::RegWords& r);  // +0x308 bits 23-28
int area_of(const World::RegWords& r);    // +0x30C bits 7-12
int conf_of(const World::RegWords& r);    // +0x300 bits 25-28
// Rounds with a filed match. The regulation's own count (+0x300 bits 19-24) equals it for every regulation of 133 career captures (probes 33, 39, 42, 45,
// 47, 48, 101 and 114), so the field is not kept up to date: read this instead.
int filed_rounds(const World& w, int reg);

// League-type periods (Competition_Regulation_IsLeagueType 0x1414CF750: period below 16 in mask 0xF9C2).
bool is_preliminary_type(int period);  // 0x1414CFBC0, the table 0x142979EB8: rounds that do not take another regulation's teams, a continental cup's qualifying ties among them
bool is_league_type(int period);
// Periods of a club's own league (1, 6, 11 and 49: mask 0x2000000000842), as Competition_Team_FirstLeagueRegulation (0x141510160) tests.
bool is_first_league_period(int period);

// The first regulation in table order whose period is a first-league period and whose live list holds the team handle; -1 if none.
int first_league_regulation(const World& w, uint32_t team);

// Competition_Regulation_ParentOrSelf (0x141512D00): the regulation's parent (+0x76) when it has one, else the id itself (also when the id has
// no row).
int regulation_parent_or_self(const World& w, int reg);
// Competition_Regulation_GetChildIds (0x141548B00): the regulations whose parent it is, the groups of a group stage, in the order of their numbers.
std::vector<int> regulation_children(const World& w, int reg);
// The regulation before this one in its competition (row +0x7A); a group's is its parent's. -1: none.
int previous_stage(const World& w, int reg);
// The matches of each day of the year, in the day table's order (its rows hold record numbers).
std::vector<std::vector<const Match*>> matches_by_day(const World& w);
// A competition's regulations (Competition_Code_ListRegulations 0x14150B860) by the place of their period in one of two lists (0x1414CE390): its stages,
// or with `groups` its parts, the groups in place of the group stage.
std::vector<int> competition_regulations(const World& w, int code, bool groups = false);
// A part of a whole competition (0x14150AF30): its first regulation of a kind, those with the same parent counted once; -1 when it has none.
// which: 0 the qualifying ties, 2 the group stage, any other a type (+0x84: 1 and 5 a league, 3 the knockout rounds).
int competition_stage(const World& w, int code, int which);
// Competition_Regulation_ListsTeamCompetition (0x141548510): the regulation takes a team competition slot (team +0x2EC): type (+0x84) 1, 5
// or 6, or id 9, 41, 77 or 104; else not when it has a child regulation (+0x76 parent), nor type 4 with +0x230 == 0. False without a row.
bool lists_team_competition(const World& w, int reg);
// Whether the team is in the regulation's competition (0x14151D340): the live list of its parent, or its own. False without a row.
bool lists_team(const World& w, int reg, uint32_t team);
// Competition_Regulation_IsSuperCup (0x141547410 over Competition_SuperCupRegulationList 0x1414CD170): a regulation of period 3.
bool is_super_cup(const World& w, int reg);
// The last regulation of a country (area) with this period in table order, as the game's scans of a country's list keep it; -1 when none.
int last_country_regulation(const World& w, int country, int period);
// Competition_Country_FindRegulationByPeriod9 / 10 / 13 / 23 (0x140ED7810, 0x140ED7930, 0x140ED7A50, 0x140ED66A0): the first regulation of the
// regulation's country (+0x30C bits 7-12; 0 when it is not in the table) with that period; 0xFFFF when none.
int country_regulation(const World& w, int reg, int period);
// Competition_Regulation_FindPromotionPlayoff (0x1415437A0): the promotion play-off (period 4) of a second division's country, 0xFFFF when none.
int promotion_playoff(const World& w, int league);
// The national cup of a league (0x141542D30): the first regulation of period 2 of a league-type regulation's country; -1 when none.
int national_cup(const World& w, int league);
// Cup periods (2, 16, 17), the filter of the cup regulation list 0x1414CCC00.
bool is_cup_period(int period);
// Competition_Regulation_IsCup (0x1415470F0): the regulation is in that list (a table row of a cup period).
bool is_cup(const World& w, int reg);

// Confederation group of a regulation's +0x300 confederation field (0, 2: 2; 1: 0; 3: 5; 5: 1; 6: 4; any other: 6).
int confederation_group_of(int conf);
// Confederation group of a regulation (0x141511070): through its parent (+0x76) when it has one; 6 when either has no words.
int confederation_group(const World& w, int reg);
// Confederation group of a national team (Confederation_ByNationKind 0x142980250 by its kind): 0 Europe, 1 South America; 6 for any other team.
int nation_group(const World& w, uint32_t team);

// Calendar zone of a regulation: 0 for regulation 99, else the area's zone (CompetitionTables::area_zone, 5 when absent).
int regulation_zone(const World& w, const CompetitionTables& t, int reg);
// Calendar type of a regulation (0x1415762A0): its zone for league-type regulations and regulation 99, else 5.
int calendar_type(const World& w, const CompetitionTables& t, int reg);

// Competition_Regulation_IccZone (0x141577380): the regulation has an area other than 0 and 0x1D whose zone (CompetitionTables::area_zone, 5 when absent) is 0
// or 3. shortcut: as icc_eligible's.
bool icc_zone(const World& w, const CompetitionTables& t, int reg);

// Competition_Team_IccEligible (0x1415773E0, read 2026-11-22): the club's first league regulation (first_league_regulation) is of such
// an area (icc_zone). shortcut: the game also passes every club when EditData
// +0x1787B58 == 0x56 (no World field; 0xFFFFFFFF in probes 58-60).
bool icc_eligible(const World& w, const CompetitionTables& t, uint32_t team);

// The first and the last day of the season a club is in today: July to June, or the calendar year where the summer lies within a season.
struct Season { uint32_t first, last; };
Season club_season(const World& w, const CompetitionTables& t, uint32_t team);

// Competition_Standings_IsTeamInRelegationZone (0x141546F40): the team is among the last N of the regulation's table, N the kick-off row's +0x34, in a
// league with a division below (+0x7E).
bool in_relegation_zone(const World& w, const CompetitionTables& t, int reg, uint32_t team);
// The last table place of a country's first division that leads to a continental cup (0x141541160), 0 for none. kind of the game's slot table: 1 the
// Champions League, 2 the Europa League, 3 and 4 the Asian cup, 7 the Libertadores (qualifying places among them).
int last_place_into(const World& w, const CompetitionTables& t, int league, int kind);
// The second stage a half season's title is played for, by its league (periods 7 and 8: 0x141545460); 0xFFFF when there is none.
int second_stage(const World& w, int league);
// Competition_Standings_IsTeamPromoted (0x141547B60): the team goes up from its second division: the play-off winner, then the table from the top
// without reserve sides, up to the kick-off row's +0x30 clubs in all.
bool is_promoted(const World& w, const CompetitionTables& t, int league, uint32_t team);

// sub_1415718E0 on Competition_Team_GetLeagueRegulation(team, mode 0): the team's first league regulation is 19 or 80 (false without a team).
bool league_regulation_19_or_80(const World& w, uint32_t team);
// Team_IsParentPairInLeague19or80 (0x1415719D0): a reserve side in league 19 or 80 whose parent club plays in one of them too.
bool reserve_pair(const World& w, uint32_t team);
// Player_YoungOrRegulatedLeague (sub_1415717F0): age <= 24, or the team slot's league regulation is 19 or 80, or (on loan) the loan club's.
bool player_young_or_regulated(const World& w, uint32_t player);

}  // namespace pes::ml
