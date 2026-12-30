// What the original's pages of negotiations say: from the talks and the players of the career to the content of the screen (src/screens/negotiation_view.h).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "ml/career_view.h"
#include "ml/player_card.h"
#include "screens/negotiation_view.h"

namespace pes::platform {

enum class NegotiationList : uint8_t { my_team, other_teams, youth };

screens::NegotiationRow negotiation_row(const CareerSession& session, NegotiationList list, const ml::view::PlayerCard& player);

// The pages about a player, in the order the shoulder buttons turn them: his sale and his contract, or his purchase; then who he is.
size_t negotiation_pages(NegotiationList list);
struct NegotiationPanel { std::string title; screens::NegotiationPage page; };
NegotiationPanel negotiation_panel(ui::Library& lib, const CareerSession& session, const CareerScreens& screens, NegotiationList list, const ml::view::PlayerCard& player, size_t page);

}  // namespace pes::platform
