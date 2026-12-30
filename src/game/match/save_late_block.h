// The late block: a shot from so near, or one that he sees so late, that the goalkeeper can only throw himself in its way.
// Source: PES2021.exe 1.01.00, 0x140588CA0.
// fidelity: exact against the original function run in the emulation oracle, with made-up situations (save_late_block_check.py).
#pragma once

#include "match/save_decision.h"

namespace pes::match {

// `may_handle`: as SaveDecisionView. Of the view `last` and `thorough` are not used.
SaveWays::Late judge_late_block(const SaveSituation& s, const SaveJudgeView& v, bool may_handle);

}  // namespace pes::match
