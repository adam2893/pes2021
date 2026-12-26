// The user-team development pass (D2b, FUN_141328ED0; disassembly and decompile read 2026-11-29 / 2026-12-03, FINDINGS "B10"). It runs
// daily on the user club (EditData_FindTeamByKind kind 3), after the day's ability writer and before ML_PlayerDevelopment_DailySample,
// and draws nothing:
//   1. hold = World::training_hold_key is the invalid ref (EditData +0x16ECBCC).
//   2. With hold and gate A (window_month_turn): the squad listed by fame (+0x13C >> 6 & 0xFFF) and by the condition-2 rating (code 0xD),
//      each sorted descending by MSVC std::sort (FUN_1413279C0); a player among the first four entries of either list, or the captain
//      (formation +0x251), gets PlayerDev_AddProgress(1).
//   3. Each squad player in roster order: with hold, PlayerDev_TrainingCapPairs then PlayerDev_TrainingApply (ml/user_training.h);
//      n = PlayerDev_NextPhase(record, 1, 0) with PlayerDev_SpecialPhaseGate (special_phase_gate below). Unless locked (old phase != 0,
//      a table entry with +0x110 <= 14): n in 1..0x16 sets the phase, the bucket = the phase's bucket flag (+0x27) and
//      MLUser_DevPass_Notify (entry +0x110 = 0); otherwise an old phase in 1..0x16 whose PlayerDev_Bucket (dev_bucket) is higher than
//      the bucket takes it, with the same notify.
// Not modelled (tracked in private-reference/b10/notes.md; each counted in the report when reached): the special-phase gates of phases
// 1, 2, 18, 19, 20 and 21 (their inputs are not in the World; the gate is taken as false, so the candidate is skipped; where
// the World's data already excludes the phase, special_phase_excluded answers and nothing is counted), the 40-entry
// stamp table +0x181C1B0 the phase change writes (read only by gates 18 and 19), the Notify history list +0x16C6CF0 and its messages,
// and FUN_141794410 (S1d).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

struct UserDevPassReport {
  bool ran = false;          // a user club was found
  bool hold = false;         // training_hold_key invalid: the training rules and gate A run
  bool gate_a = false;
  int progress_awards = 0;   // AddProgress(1) calls of step 2
  int phase_changes = 0;
  int bucket_raises = 0;
  std::array<int, 23> unsupported_gate{};  // per phase: candidates that reached an unported special-phase gate (taken as false)
  std::vector<std::string> issues;
};

// Calendar_IsWindowMonthTurn (0x141577530, disassembly read 2026-12-03) on today: today's window status (FUN_14150D990 with its first
// flag 1) is 1 or 2, and the first day from tomorrow (up to 365 days) whose status (flag 0) is 1 or 2 lies in another month. The status
// is ml::event_day_status's event part, ml::season_event_day or a match of any two known teams on the day (flag 1: any match dated that day; flag 0: one not yet played).
// FUN_14151CC70's side and national checks are not read: probable.
bool window_month_turn(const World& w, const MlTables& t);

// PlayerDev_AddProgress (0x141537040, decompile read): progress += delta (clamped at 0 below); a positive delta reaching 0xFF - delta
// leaves 0xFF alone, else gives 0xFF to a player outside the manager's club (World::club_job) and, to one inside it, 0xFF only when his
// table entry's +0x10C is at least 100 and the highest +0x10C among the squad players with progress 0x80..0xFE, otherwise 0xFE.
void add_progress(World& w, uint32_t idx, int delta);

UserDevPassReport user_dev_pass(World& w, const MlTables& t);

}  // namespace pes::ml
