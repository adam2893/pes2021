// The development phase rules of a player record's bytes +0x150 (phase), +0x151..+0x154 (the four category-pair scores, signed) and
// +0x155 (progress), over the PlayerDev_Phases rows (DevTables::phase_rows, 0x1429848E0) and the category pairs (DevTables::pairs,
// 0x14297B0C0). Read from the decompiles of PlayerDev_NextPhase (0x141539380), PlayerDev_PhaseCandidates (0x141537340), its per-phase
// check PlayerDev_PhaseCheck (0x141538040), FUN_1414DB8C0 (a category's score) and the bucket rule FUN_141537D80. The setup's phase pass
// (MLSetup_DevPhasePass) and the season's development use them.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "team/dev_sample.h"

namespace pes::ml {

struct DevBytes {
  int phase = 0;                  // +0x150
  std::array<int8_t, 4> pair{};   // +0x151..+0x154
  uint8_t progress = 0;           // +0x155
};

// FUN_1414DB8C0: a category's score: minus the pair byte when the category is the pair's first, the byte when it is the second, 0 for
// a category in no pair (8 included).
int category_score(const DevBytes& d, const pes::team::DevTables& t, int category);

// PlayerDev_PhaseCheck: {qualifies, progress reached} of phase `phase` (1..22) for the record.
std::array<bool, 2> phase_check(const DevBytes& d, const pes::team::DevTables& t, int phase);

// PlayerDev_PhaseCandidates: the phases 1..22 whose category is not below the current phase's and whose check passes both ways, in the
// game's order (by the row's order byte +0x28; between two of category 3, one holding the record's best category first; between two of
// category 5, the higher score sum first; otherwise in phase order). With fewer than two, in phase order.
std::vector<int> phase_candidates(const DevBytes& d, const pes::team::DevTables& t);

// PlayerDev_NextPhase with its third argument 1 (the phase pass's call): the first candidate other than the current phase with a higher
// rank (+0x2C) and the next-phase exclusion flag (+0x26) clear; 0 when there is none.
int next_phase(const DevBytes& d, const pes::team::DevTables& t);

// FUN_141537D80: the bucket (+0x140 >> 30) of a phase with the bucket flag (+0x27) and category 1, 3 or 5: 1 below the category's first
// progress mark, 2 below its second, else 3; 0 otherwise.
int dev_bucket(const DevBytes& d, const pes::team::DevTables& t);

}  // namespace pes::ml
