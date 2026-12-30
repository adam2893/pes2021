// The original's page of an offer's conditions in the running career: a first offer, the next round of open talks, or a new contract for a player of the club.
// Evidence: FINDINGS 2026-12-30 (the offer conditions).
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"
#include "ml/user_commands.h"
#include "ml/user_precheck.h"

namespace pes::platform {

// `changed` is called once something has been done and what did it is closed; `day_over` when that took the last hour of the transfer deadline day: the
// career goes on to the next day then. `compare`: the list that has the menu compares the others with this player, or with nobody any more.
struct ActionCalls { std::function<void(uint32_t now)> changed, day_over; std::function<void(bool on)> compare = {}; };

// `offer`: a transfer, a loan or a renewal, without its terms. The menus have asked check_command before.
void open_offer(Pages& pages, CareerSession& session, const CareerScreens& contents, const ml::UserCommand& offer, ActionCalls calls, uint32_t now);
void open_next_offer(Pages& pages, CareerSession& session, const CareerScreens& contents, size_t list, size_t slot, ActionCalls calls, uint32_t now);

// What the original tells the manager when its check before a command does not allow it (outside its picture where it has no words). True: refused.
bool tell_refusal(Pages& pages, const CareerSession& session, int command, uint32_t player, const ml::PrecheckResult& check, uint32_t now);
// After a command: the hours it took on the deadline day.
void command_ran(Pages& pages, CareerSession& session, int command, const ActionCalls& calls, uint32_t now);
// "Enter Transfer Negotiations.", how many more players the club may talk about, and whether the budget is short of it.
std::string start_question(const CareerSession& session, bool over_budget);

}  // namespace pes::platform
