#pragma once
// The sentence under "diary" in a career's main menu.
// fidelity: 0x140F3AFD0, static (probable): the scene of today that was seen last, by the manager's answer; on other days how the followers moved since he
// last went on, or one of seven remarks drawn by chance (fan club, place in the ranking, a player close to him, his tactics).
#include <optional>

#include "competition/league_order.h"
#include "ml/career_texts.h"

namespace pes::ml {

// draws: the original takes them from the career's generator each time the menu is built (register S1b-M8); the caller gives one of its own.
// None: the manager has no club. The scenes from 154 on, the talks before a match, have no sentence in the original's list: such a day counts as one without.
std::optional<TextLine> diary_line(const World& w, const MlTables& t, pes::competition::Xorshift128& draws);

}  // namespace pes::ml
