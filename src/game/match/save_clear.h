// A goalkeeper clears the ball with his foot: outside his penalty area, inside it when he may not use his hands or has no time to, and on his goal line. When an opponent is almost
// there he only pokes it away as well as he can.
// Source: PES2021.exe 1.01.00, 0x140585020 (the clearance) and 0x1405863D0 (the makeshift kick).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations and made-up answers of the look for a kick (save_clear_check.py).
#pragma once

#include <functional>
#include <optional>

#include "match/kick_situation.h"
#include "match/save_decision.h"

namespace pes::match {

// Whether he finds a movement for this kick now: the match frames until his foot is at the ball. 0x1406B4580
using KickTrial = std::function<std::optional<int32_t>(const KickOrder&)>;

// The ball as hard as he can that way; `dives`: a makeshift kick.
KickOrder clearing_kick(float direction, bool dives = false);

// `beaten`: as judge_block. `last`: the frame up to which he looks.
SaveWays::Clearance judge_clearance(const SaveSituation& s, const SaveJudgeView& view, const SaveDecisionView& decision, const Beaten& beaten, int32_t last, const KickTrial& kick);
bool judge_makeshift(const SaveSituation& s, const SaveJudgeView& view, const KickTrial& kick);

}  // namespace pes::match
