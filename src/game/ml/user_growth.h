// The user club's daily training growth (B10b): the per-player loop of ML_UserClub_DailyStep (0x1412E3500, formerly WeeklyStep; it runs every day, probe 81
// leg B) calls FUN_141535AE0(rec, &days, 0, 0, 0x1E) for every record Player_IsInUserClub (0x1412DC6C0) accepts, in record order, then
// PlayerDev_AddProgress(rec, 2) when the player's position rating 0xD rose. FUN_141535AE0 sums, per ability of MLUser_TrainingAbilityList
// (the 25 of MLSeason_DevAbilityOrder, then 0x1429829E0's 3), an age term, a training term and a match term, and FUN_1415358D0 adds the
// truncated sum to the player's int16 accumulator in the user training table (World::TrainingEntry::acc, FUN_1412DB3A0); a carry of
// 10,000 moves the ability by one. No draws. Read from the decompiles and disassembly (private-reference/b10/notes.md, 2026-12-04
// session 82).
// Not modelled: the kind-10 path and the other helpers of the weekly step's loop (FUN_1415315C0, FUN_1412E0540, FUN_1412E1590,
// FUN_1412DC210). A user match without a result record leaves the match term off (reported).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// FUN_1412DB3A0: adds n to the accumulator of Player_GetField id `id` and returns the ability carry. Ids above 0x6B: no change, 0.
int growth_accumulate(int16_t& acc, int id, int n);

// Player_IsInUserClub (0x1412DC6C0) for Master League: false for an invalid ref, without a kind-3 club or in states 5 and 6; true when
// the slot-0 team is the user club, when loaned (+0x14A bit 0) with the loan owner (+0x160) the user club, or in state 3.
bool in_user_club(const World& w, uint32_t idx);

// FUN_14153C6B0: the training term's teammate factor of player `idx` (0..1).
float growth_teammate_factor(const World& w, const DevelopmentTables& t, uint32_t idx, std::vector<std::string>* issues = nullptr);

struct UserGrowthReport {
  int players = 0;     // records grown
  int carries = 0;     // ability changes
  int progress = 0;    // AddProgress(2) calls
  std::vector<std::string> issues;
};

// FUN_141538430: the match term's factor from the player's phase trait 1 (by bucket: 1.05, 1.1, 1.2; else 1).
float growth_rating_factor(const World& w, const DevelopmentTables& t, uint32_t idx);
// FUN_141538720: the match term's squad factor of `team` for the match: the captain's traits 3 / 4 / 5 (row ints +4..+0xC) and each
// member whose first trait 8 player appears in the match, by his match rating.
float growth_squad_match_factor(const World& w, const DevelopmentTables& t, uint32_t team, const Match& m);
// The league weight of FUN_141535AE0: the rounds of the team's first league regulation (Competition_Team_FirstLeagueReg); type 6 sums the
// same-country league regulations of periods 12-13, a regulation with children sums them. 30 when the team has no league regulation or
// it has no table row; 0 (the caller then turns the match term off) when the rounds sum to 0.
int growth_league_rounds(const World& w, uint32_t team);

// The growth of the days to come, on a copy of the player; nothing in the career changes. raw: the training as `kind` says and terms of its own
// (kind 0x1E then stands for none); else kind 0x1E is the training he does.
struct GrowthOutlook { int kind = 0x1E; bool raw = false; };
void growth_outlook(const World& w, const DevelopmentTables& t, uint32_t idx, pes::team::DevSamplePlayer& d, uint32_t days, const GrowthOutlook& how);

// One growth pass over `days` days. The user club's match of today (ML_UserMatch_Prepare's id) supplies the match term through its result
// record; a match without one is reported and leaves the term off.
UserGrowthReport user_growth_step(World& w, const DevelopmentTables& t, uint32_t days);

}  // namespace pes::ml
