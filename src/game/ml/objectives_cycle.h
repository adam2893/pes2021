// The owner-objective cycle of the Master League day (B7a step 2; FINDINGS "B7 owner objectives", plan private-reference/b7/plan_b7a.md).
//
// Each objective id (0..88) has up to two condition objects in the game (the 89 records of 0x38 at 0x1434C4630, built at startup):
// a Judge (record +0x10, the activation condition) and a Request (record +0x18, the evaluation). They are instances of 121 classes in
// six families (OwnerEventListTask / OwnerMiddleTask / OwnerSeasonTask x Judge / Request). Here a class is a function behind
// `ObjectiveClass`; an id whose object exists but whose class is not ported has no function and reports `unsupported` (the record is
// then left as it is, never decided as false).
//
// Not modelled: the owner meeting that assigns the season objectives (OwnerObjective_AssignSeason, S1d), the manager history entries of 0x14132E2A0 (manager_streaks_after_match).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// The user's match the condition objects read (owner +0x50 +0x35960). Probe 74: on a user match day it holds that day's match,
// already played, when the day step and the flagged evaluation run; empty on other days (probable, ten match days).
struct ObjectiveMatch {
  bool present = false;  // u16 +8 (the match) and u16 +0xA (its regulation) not 0xFFFF; MLObjectives_EvaluateFlagged needs both
  int reg = 0xFFFF;      // u16 +0xA
  // u32 +0xC: the match record's leg (+4 bits 28-29: 2 single match, 0 first leg, 1 second leg), 3 when empty (an empty record's
  // bits). The Judges need it != 1, the Requests != 0. probable: equal to the record's leg on all 9 logged blocks of probe 74 (8 single
  // matches, one empty; private-reference/b7/blocks74.tsv); 0 and 1 not logged, but with +0xC != 0 on a first leg, ids 41 and 45 would
  // fail there (Competition_Match_TeamOutcome is 3 until both legs are recorded) and probe 42 shows them advancing through two-leg ties.
  uint32_t state = 3;
  uint32_t round = 0;    // u32 +0x10: the match's index in its competition (probe 74: the ICC's three matches 0, 1, 2; league fixture 1: 0)
  int id = 0xFFFF;       // u16 +8: the match record (Match::record)
};

// The block as the cycle reads it: the managed club's match of today (+0xC its leg, +0x10 its round, +8 its record), else empty.
// fidelity: behavioural. The block's writer is not read; probe 74 shows this on every dumped and logged day (FINDINGS "B7a block").
ObjectiveMatch objective_match_today(const World& w);

// What the conditions judge against. `club` is the managed club: OwnerObjective_Cond_GetMatchContext and the conditions ask
// EditData_FindTeamByKind for kind 0 of manager 0, the manager's club job (World::club_job), never the national-team job.
struct ObjectiveContext {
  const World& w;
  const MlTables& t;
  const ObjectiveMatch& match;
  uint32_t today = 0;
  uint32_t club = 0xFFFFFFFFu;  // team handle; invalid when the manager has no club
  // The game's second generator (pes::competition::XorshiftAlt), held by the host; null stands for the game's missing object.
  pes::competition::XorshiftAlt* alt = nullptr;
};

// The Judge object's outputs after its prep (slot 3, 0x140EBFBE0) and condition (slot 2): object +8 team, +0xC squad ref, +0x14
// regulation, +0x18 news parameter, +0x1C "reset record 36", +0x20 counter.
struct JudgeResult {
  bool fires = false;
  uint32_t team = 0xFFFFFFFFu;
  uint64_t squad_ref = 0xFFFF;
  uint16_t reg = 0xFFFF;
  uint32_t news_param = 0;
  bool reset36 = false;
  uint32_t counter = 0;
  bool unsupported = false;  // the class is ported but an input it reads is not modelled: not decided, reported
};

// The Request object's result bytes after its prep (slot 3, 0x140EBF490: 0xFFFF0000) and condition: [0] achieved, [1] failed,
// [2..3] regulation. `counter` is object +0x14, passed in and out for the ids that keep one (+0x28 bits 2..9).
struct RequestResult {
  bool achieved = false;
  bool failed = false;
  uint16_t reg = 0xFFFF;
  bool unsupported = false;  // the class is ported but an input it reads is not modelled: nothing decided, reported
};

using JudgeFn = void (*)(const ObjectiveContext&, JudgeResult&);
using RequestFn = void (*)(const ObjectiveContext&, RequestResult&, uint32_t& counter);

// One condition object: `name` is the class (RTTI, menuutility::Owner*Task*), null when the id has no object; `judge` / `request` null
// when the class is not ported.
struct ObjectiveClass {
  const char* name = nullptr;
  JudgeFn judge = nullptr;
  RequestFn request = nullptr;
};
struct ObjectiveClasses {
  std::array<ObjectiveClass, 89> judge{};
  std::array<ObjectiveClass, 89> request{};
};
// The classes the game builds (probe 62b's objects, per id) with the ported ones filled in.
const ObjectiveClasses& objective_classes();

// OwnerObjective_ResetRecord (0x140FB5C80): nothing for state 4; else idle, no dates, regulation, team and squad cleared, +0x1C bits 0
// and 9, +0x20 bits 6..11 and +0x28 bits 0..9 cleared.
void reset_objective(OwnerObjective& r);

// The tier of the user club's league (FUN_140EC2530) and the season-task ids it offers (OwnerObjective_TierList_Fill 0x140EC2F00).
int objective_tier(const World& w);
std::vector<int> objective_tier_list(const World& w);

// How the season objectives stand: their reward key (OwnerReward_Objectives 0x140FB5D10; 0 none), the state they have together
// (OwnerReward_Evaluate 0x140FB64B0: Achieved when all are, Active while one is, else Failed; 0 none) and the table position keys 4 and 5 ask for
// (OwnerReward_TargetPosition 0x140FB6230; -1 for the others).
struct OwnerEvaluation {
  int key = 0;
  int state = 0;
  uint32_t target = 0xFFFFFFFFu;
};
OwnerEvaluation owner_evaluation(const World& w, const FinanceTables& t);

// MLObjectives_Event19 (0x14132DFB0, every ML_DayDriver pass in game kind 9): on a day with calendar event 0x19 every finished record
// (2, 3, 5) and every record whose id has no Request object is reset; then MLObjectives_EvaluateFlagged (0x14132D4F0), every day.
void objectives_event19(World& w, const MlTables& t, const ObjectiveMatch& match, ObjectiveDayReport& rep,
                        const ObjectiveClasses& classes = objective_classes());

// MLObjectives_EvaluateMatchTasks (0x14132D800), from ML_UserMatch_PostFlow (0x1412FD680) through 0x14132E2A0 after the user's
// match: with a match in the block (+8 and +0xA set), every active record of ids 2, 6 and 15..34 (mask 0x7FFFF8044) is evaluated
// without a counter; a result regulation other than 0xFFFF is written to +0x0C; achieved -> 2, failed -> 3 (today, bit 0). No
// counter re-derivation (unlike EvaluateFlagged).
void objectives_match_tasks(World& w, const MlTables& t, const ObjectiveMatch& match, ObjectiveDayReport& rep,
                            const ObjectiveClasses& classes = objective_classes());

// The rest of 0x14132E2A0 after EvaluateMatchTasks (read 2026-12-01, private-reference/b7/f2e2a0.asm): with a match in the block whose
// record has a regulation, the user-controlled side's club (not a national or special side) updates World::streaks: a win (0x1414E1A70
// names the club) adds one to `wins`, else clears it; a defeat (Competition_MatchRecord_TeamOutcome == 1) adds one to `losses`, else
// clears it; in a league-type regulation (Competition_Regulation_IsLeagueType) `league_wins` / `league_losses` follow the same rule,
// other matches leave them. The per-club history entries and the +0x1824474 counters it also writes are not modelled.
void manager_streaks_after_match(World& w, const ObjectiveMatch& match);

// ML_DayDriver (0x1413061AF, game kind 9): on a day with calendar event 0x19 and EditData +0x1795D25 (World::august_start) clear, both
// streak words are cleared (+0x2B0 bits 0-23, +0x2B4 bits 0-27).
void manager_streaks_day_driver(World& w);

// MLObjectives_DayStep (0x14132DC10, from ML_DayStep_Outer in game kind 9): MLObjectives_EvaluateActive, then the activations, with
// the 30-day reset of finished records on a day with an activation.
// `alt`: the host's second generator, read by the OwnerWatchCpFinal Judge (id 39); null as when the game has no such object.
void objectives_day_step(World& w, const MlTables& t, const ObjectiveMatch& match, ObjectiveDayReport& rep,
                         const ObjectiveClasses& classes = objective_classes(), pes::competition::XorshiftAlt* alt = nullptr);

}  // namespace pes::ml
