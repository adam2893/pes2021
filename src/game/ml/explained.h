// What the staff explains once in a career (stage UI-4, static, probable): each page asks its own byte of EditData (+0x1795D26 to +0x1795D3D), sets it and
// shows a letter. Read: 0x140CD1EA0 (the career's menu), 0x140B40A70, 0x140B79270, 0x140B37B20, 0x140C834C0, 0x140BAF0C0, 0x140B8D080, 0x140B85170.
// Explanations of parts this program does not have are left out: two of the way into a match (+0x1795D3E, +0x1795D3F).
#pragma once
#include <cstdint>
#include <optional>

#include "ml/ml_day.h"

namespace pes::ml {

// Kept in saves by these numbers (World::explained): new ones go to the end. `performance` belongs to the page "Team Status", which the original's menu does
// not offer; until 31 December 2026 this program showed it at "Club Performance" by mistake.
enum class Explained : uint8_t { welcome, signing, no_club, search, team_roles, player_status, training, skill_training, favourites, performance, skip_match };

uint32_t explanation_text(Explained what);
bool was_explained(const World& w, Explained what);
void set_explained(World& w, Explained what);
// What the career's menu has to explain now: that he has no club, the welcome, his first signing.
std::optional<Explained> menu_explanation(const World& w);

}  // namespace pes::ml
