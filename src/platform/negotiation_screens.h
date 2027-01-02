// What the original's pages of negotiations say: from the talks and the players of the career to the content of the screen (src/screens/negotiation_view.h).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "ml/career_view.h"
#include "ml/director_comments.h"
#include "ml/player_actions.h"
#include "ml/player_card.h"
#include "screens/negotiation_view.h"
#include "screens/staff_report_view.h"

namespace pes::platform {

using ml::view::NegotiationList;

// The date and what may still be spent, at the top of every page about players and money.
ui::Scene budgets(ui::Library& lib, const CareerSession& session, const CareerScreens& contents);

screens::NegotiationRow negotiation_row(const CareerSession& session, NegotiationList list, const ml::view::PlayerCard& player);

// The pages about a player, in the order the shoulder buttons turn them: his sale and his contract, or his purchase; then who he is.
size_t negotiation_pages(NegotiationList list);
struct NegotiationPanel { std::string title; screens::NegotiationPage page; };
NegotiationPanel negotiation_panel(ui::Library& lib, const CareerSession& session, const CareerScreens& screens, NegotiationList list, const ml::view::PlayerCard& player, size_t page);

// The sports director's words on a page (ml/director_comments.h): as many as it shows, each on a line of its own.
std::string written(const CareerSession& session, const std::vector<ml::Comment>& comments, size_t limit);

// What the original asks before a choice of the player's menu is carried out: accept, accept_renewal, exercise_option or sign_youth.
std::string action_question(const CareerSession& session, const CareerScreens& screens, ml::view::PlayerAction action, NegotiationList list, uint32_t player);

// The staff's letter after a deal (accept, accept_renewal, exercise_option, sign_youth, release). To be made before the choice is carried out, as the talks are
// gone afterwards; `close_report` then fills in the budgets and clears the career's notes about them.
screens::StaffReport deal_report(const CareerSession& session, const CareerScreens& screens, ml::view::PlayerAction action, NegotiationList list, uint32_t player);
void close_report(CareerSession& session, const CareerScreens& screens, screens::StaffReport& report);

// A question as the original ends it (0x140CC2CF0): on the transfer deadline day with the hours `command` takes, then "Proceed?".
std::string with_proceed(const CareerSession& session, std::string question, int command);

}  // namespace pes::platform
