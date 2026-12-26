// The setup's development-phase pass, MLSetup_DevPhasePass (0x141329EF0), both start types (EditData +0x17893F4; the Original Lineup branch,
// read 2026-11-27, adds the user team's 0x14/0x15 specials and the random 0x16 pick, see creation_dev_pass). Competition_MLSetup_BuildRankings
// runs it after Competition_MLSetup_SetFame and before the contract remap. Read from the decompiles and disassembly of the pass,
// PlayerDev_ComputeRecord (0x1415396D0) with its third argument 1, PlayerDev_AssignTeamPhase (0x141327EC0), PlayerDev_SetSpecialPhase
// (0x14153E150), FUN_141538370 (a phase's progress mark), FUN_1414DB7D0 (add to a category's score) and Player_GetRatingByRef
// (0x141513110, the registered position's rating at condition 2).
//
//   1. The fame range of all player records (+0x13C >> 6 & 0xFFF, Player::f13c).
//   2. Every team with a valid handle, kind other than 0x7B and +0x420 & 0x1C000000 clear, in record order:
//      a. over its squad, the players with the highest rating (ties all kept), those with the highest fame (ties kept) and the squad's
//         fame range; the captain (formation +0x251, a roster index below the squad count, else none);
//      b. each squad player: the record bytes of PlayerDev_ComputeRecord with both fame ranges, his phase kept; +10 progress for each of
//         the rating list, the fame list and the captaincy (byte arithmetic); then PlayerDev_AssignTeamPhase with the team;
//      c. the user's team (+0x41D == 0): among its players whose phase is not 0 and of category 3, 5 or 6, those of the highest such
//         category; the first with the lowest progress gets PlayerDev_SetSpecialPhase(record, his phase, 1, 1, 1) (call site
//         0x14132AB82). Its side tables (+0x16ECBCC, +0x1798AB0, +0x181C1B0) have no World reader and are not built.
//   3. Every record with a valid ref whose state (+0x13C & 0xF) is not 0, 3, 5 or 6: the record bytes of PlayerDev_ComputeRecord with the
//      global fame range only, phase 0, then PlayerDev_AssignTeamPhase with no team.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "ml/dev_phase.h"
#include "ml/ml_day.h"
#include "team/dev_sample.h"
#include "team/rating.h"

namespace pes::ml {

// PlayerDev_ComputeRecord's progress byte (+0x155) with its third argument 1: 192 / (fame range) * (fame - minimum) over all players,
// averaged with the same over the team's range when one is given (team_max != 0 and team_min != 0xFFFFFFFF), rounded half away from
// zero; times field 0x30 / 6, rounded; times 0.9, rounded; +10 when the skill flag skill_ids[0x26] is 1; + age - 15. Single-precision
// floats, uint32 differences and x86 conversions (a NaN or out-of-range float converts to INT_MIN, as cvttss2si), byte arithmetic.
uint8_t compute_progress(uint32_t fame, uint32_t all_max, uint32_t all_min, uint32_t team_max, uint32_t team_min, int f30, bool skill,
                         int age);

// FUN_141538370: the progress a phase starts at for a level (1..3), from the phase's category.
uint8_t phase_progress_mark(const pes::team::DevTables& t, int phase, int level);

// ML_PlayerDevelopment_DailySample's scan (0x141328230, read 2026-11-29; disassembly 0x14132838C-0x141328456): a record in use, not
// the user team's, state not 3 or 5 and phase not 0x12/0x13, whose mark (+0x140 & 0x7F) is 0x12 (age, Player_GetField 0x2D, >= 30
// and slot-0 team == +0x164) or 0x13 (age >= 30) takes that phase with PlayerDev_PhaseProgressMark(phase, 0), its bucket cleared,
// and leaves the sample. No draws. The marked phases are category 6/7, which pes::team::daily_dev_sample skips without drawing, so
// applying the marks before the sample gives the game's draws. Returns the number of records marked.
size_t apply_sample_marks(World& w, const pes::team::DevTables& t);

// ML_PlayerDevelopment_DailySample after a step (0x141328230, disassembly 0x14132899B-0x141328A40, read 2026-11-29): with the new
// pairs and progress stored, PlayerDev_NextPhase(record, 0, 0) (EDX = R8D = 0: the gates run with team flag 0, so phases 1, 2,
// 13-17, 20 and 21 fail them, and 0x12/0x13 need progress 0xFF, which a step cannot reach) is ml::next_phase. A result in 1..0x16
// becomes the phase, with bucket FUN_141537D80 (dev_bucket); otherwise a current phase in 1..0x16 whose bucket flag (+0x27,
// FUN_14153CC90) is set takes dev_bucket when it differs. No draws.
void phase_after_step(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t);

// PlayerDev_SetSpecialPhase with the own-phase call's arguments (level 1, copy 1, minus 1): the phase row's pair scores written over the
// record's, progress = the mark of level 1 minus 1, then the phase becomes the first candidate of the highest category (PhaseCandidates
// on the record with phase 0) with bucket 3, or 0 with bucket 0 when there is none (bucket 0 also when the row's bucket flag is clear).
void set_own_phase_special(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t);
// PlayerDev_SetSpecialPhase (0x14153E150) in general: the phase row's pair scores over the record's, progress = FUN_141538370(phase,
// level) minus 1 with `minus1`; with `copy`, the phase byte and the bucket (row +0x27 flag ? level : 0) are written, after the re-pick
// when `minus1` (as above). The Original Lineup specials call it with (0x14 / 0x15 / 0x16, level 0, copy 1, no minus1).
void set_special_phase(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t, int phase, int level, bool copy, bool minus1);

// PlayerDev_AssignTeamPhase on player `idx` with `team` (kInvalidTeamHandle for none).
void assign_team_phase(World& w, const DevelopmentTables& t, const pes::team::DevTables& dev, uint32_t idx, uint32_t team);

// The Original Lineup candidates' rule: the first index, among the eligible, with the strictly highest value, starting from 0 (so a
// later tie never replaces it and a value of 0 is never picked); -1 when none. 0x14: rating (0xD, 2) of the players under 22; 0x15:
// field 0x24 + field 0x22 of the same players.
int first_strict_max(const std::vector<int>& values, const std::vector<bool>& eligible);
// The Original Lineup 0x16 pick over the ages (field 0x2D) of the user players left in phase 0: up to n draws of Below(n), n never
// reduced (a player can be drawn again); the first drawn older than 21 (> 0x15). Its index, or -1 after n draws without one.
int phase16_pick(const std::vector<int>& ages, pes::competition::Xorshift128& rng);

// The whole pass on the World at the setup's point (squads after the loan loader, the load's captains, fame set).
void creation_dev_pass(World& w, const DevelopmentTables& t, const pes::team::DevTables& dev, const pes::team::RatingTables& rating,
                       bool original_lineup = false, pes::competition::Xorshift128* rng = nullptr);

// FUN_141321E30, the step of Competition_MLSetup_BuildRankings after the phase pass (before the contract remap): every record's morale
// (+0x13C bits 18..24) from its state then: 80 in development phase 0x12, else 60 when its team slot 0 club is its home club (+0x14C, by
// id), else 55 when +0x14A bit 0 is clear (not on_loan), else 40. No draw.
void creation_morale(World& w);

}  // namespace pes::ml
