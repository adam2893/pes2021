// The development phase rules of a player record's bytes +0x150 (phase), +0x151..+0x154 (the four category-pair scores, signed) and
// +0x155 (progress), over the PlayerDev_Phases rows (DevTables::phase_rows, 0x1429848E0) and the category pairs (DevTables::pairs,
// 0x14297B0C0). Read from the decompiles of PlayerDev_NextPhase (0x141539380), PlayerDev_PhaseCandidates (0x141537340), its per-phase
// check PlayerDev_PhaseCheck (0x141538040), FUN_1414DB8C0 (a category's score) and the bucket rule FUN_141537D80. The setup's phase pass
// (MLSetup_DevPhasePass) and the season's development use them.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "team/dev_sample.h"

namespace pes::ml {

struct DevBytes {
  int phase = 0;                  // +0x150
  std::array<int8_t, 4> pair{};   // +0x151..+0x154
  uint8_t progress = 0;           // +0x155
};

// PlayerDev_Phases row fields: the category (+0; 0 for a phase outside 0..22), pair j's category and flag (+4 + 8j, +8 + 8j), the two
// thresholds (+0x24 for which 0, +0x25 for which 1; signed) and the bucket flag (+0x27).
int phase_category(const pes::team::DevTables& t, int phase);
int phase_pair_category(const pes::team::DevTables& t, int phase, int j);
bool phase_pair_flag(const pes::team::DevTables& t, int phase, int j);
int phase_threshold(const pes::team::DevTables& t, int phase, int which);
bool phase_bucket_flag(const pes::team::DevTables& t, int phase);

// FUN_1414DB8C0: a category's score: minus the pair byte when the category is the pair's first, the byte when it is the second, 0 for
// a category in no pair (8 included).
int category_score(const DevBytes& d, const pes::team::DevTables& t, int category);

// FUN_1414DB900 (disassembly, exact): set a category's score: the pair byte becomes -v (byte negation, so -128 stays -128) when the
// category is the pair's first, v when it is the second, clamped to -100..100; a category in no pair (8 included) changes nothing.
void set_category_score(DevBytes& d, const pes::team::DevTables& t, int category, int8_t v);

// FUN_141537290 (disassembly, exact): raise a category's score by v, capped at the record's PlayerDev_CategoryScores value. Nothing for
// a category >= 8. A negative v moves to the pair partner's category (FUN_1414DB870; a category in no pair keeps itself) with -v. The new
// score is min(score + v, cap) (16-bit sum, low byte stored), written with set_category_score. Callers: PlayerDev_TrainingApply and
// PlayerDev_TrainingCapPairs (ml/user_training).
void raise_category_capped(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t, int category, int8_t v);

// PlayerDev_PhaseCheck: {qualifies, progress reached} of phase `phase` (1..22) for the record.
std::array<bool, 2> phase_check(const DevBytes& d, const pes::team::DevTables& t, int phase);

// PlayerDev_PhaseCandidates: the phases 1..22 whose category is not below the current phase's and whose check passes both ways, in the
// game's order (by the row's order byte +0x28; between two of category 3, one holding the record's best category first; between two of
// category 5, the higher score sum first; otherwise in phase order). With fewer than two, in phase order.
std::vector<int> phase_candidates(const DevBytes& d, const pes::team::DevTables& t);

// PlayerDev_NextPhase with its third argument 1 (the phase pass's call): the first candidate other than the current phase with a higher
// rank (+0x2C) and the next-phase exclusion flag (+0x26) clear; 0 when there is none.
int next_phase(const DevBytes& d, const pes::team::DevTables& t);
// PlayerDev_NextPhase with its third argument 0 (the user-team pass FUN_141328ED0 calls (record, 1, 0)): as above, but a candidate whose
// exclusion flag (+0x26) is set is taken when `gate(phase)` (PlayerDev_SpecialPhaseGate 0x14153D290) is true.
int next_phase(const DevBytes& d, const pes::team::DevTables& t, const std::function<bool(int)>& gate);

// FUN_141537D80: the bucket (+0x140 >> 30) of a phase with the bucket flag (+0x27) and category 1, 3 or 5: 1 below the category's first
// progress mark, 2 below its second, else 3; 0 otherwise.
int dev_bucket(const DevBytes& d, const pes::team::DevTables& t);

// FUN_140F17A60, called by MLTransfer_Player_Move (the loan returns), TransferManager_ExecuteDeal_B / _Mode0 and
// TransferManager_OnMessage11, and the same code inlined in TransferManager_OnContractExpired and TransferManager_OnPlayerLeaves
// (byte stores 0x140F17B0D / 0x140F17B16, 0x140F1397A / 0x140F13983, 0x140F1560E / 0x140F15617): a player who moves or leaves loses
// phase 1 or 2 (to 0) and phase 0x12 (to 0xD), each with bucket 0; any other phase stays, with its bucket.
inline void phase_after_move(pes::team::DevSamplePlayer& d) {
  if (d.phase == 1 || d.phase == 2) { d.phase = 0; d.bucket = 0; }
  else if (d.phase == 0x12) { d.phase = 0xD; d.bucket = 0; }
}

}  // namespace pes::ml
