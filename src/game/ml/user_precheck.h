// A7 UP1 / UP2: the UI's pre-check of a user command (UI_TransferOffer_PreCheck 0x140EE44E0, probable). Criteria and reading:
// docs/up1-offer-precheck-criteria-2026-12-14.md, docs/up2-precheck-2-12-criteria-2026-12-14.md; notes private-reference/t7/up1/notes.md
// "Session 127 reads", "Session 128 reads". fidelity: behavioural, static (Windows decompile with assembly checks; no PS4 pair, no
// capture).
//
// The game's UI runs this before it lets the user start a command and shows the message of a code other than 1; the dispatcher
// (ml/user_commands.h) never calls it, so nothing there refuses a command. run_validated_command is the UI's order: pre-check, then the
// unchanged dispatcher.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ml/career_texts.h"
#include "ml/ml_day.h"
#include "ml/user_commands.h"
#include "ml/user_tracker.h"

namespace pes::ml {

struct PrecheckResult {
  enum class Kind { Allowed, Code, Unsupported } kind = Kind::Unsupported;
  int code = 0;        // the game's return: 1 allowed, 0 no player record, else the message code (2 to 5, 7, 9, 10, 12 to 16, 18, 19, 21 to 23)
  std::string reason;  // Unsupported: the unread or uncovered input
  uint32_t other = 0xFFFFFFFFu;  // 21: the player whose sale waits for the last word
};

// `command`: the dispatcher command id (the pre-check's first argument). `player`: a player index. `slot`: the UI's fourth argument,
// a tracker slot (UI object +0xA8, sub_140CC4730): empty for a new offer 0xB / 0x13 / 0xC / 0xD and for 0x12; the list-0 slot for 3,
// the list-1 slot for 2, the slot of the talks for 4 and the new offers 0xF / 0x10, the player's list-2 slot (or none) for 0x14.
// Uses w.date as today. Covered: new offers, 3 and 2 without exchange players, 4, 0xF, 0x10, 0x12, 0x14 (S2, static: the branch read in the
// saved decompile, no capture); everything else is Unsupported (fail closed).
PrecheckResult offer_precheck(const World& w, const MlTables& t, int command, uint32_t player, const TrackerSlot& slot);

// What the original tells the manager for a code of offer_precheck, the switch at its end: texts of the installed game, one after the other. Empty for
// the codes it has no text for (0, 1, 16). Not here: the second sentence of code 5 when an exchange player's salary is the cause (text 17891700).
std::vector<TextLine> precheck_message(const World& w, int command, uint32_t player, const PrecheckResult& r);

// Contract_TeamPaysFeeCap (0x140EE8A50): a TeamContract without a loan date whose fee reaches UserOffer_FeeCap(player, seller) > 0. nullopt:
// the cap is not decidable.
std::optional<bool> pays_fee_cap(const World& w, const MlTables& t, const Contract* tc);

// UserClub_TrackerHoldsPlayer (0x140EE9BB0) with flag 0: in list 0 when the user squad holds the player, else list 1, some slot's
// TeamContract at round offset `back` (slot_round_contract) lists the player among its exchange players (TeamContract_IncludesPlayer).
bool tracker_holds_player(const World& w, uint32_t player, size_t back);

// sub_14156ED10: the first day from today (today itself on a day with event 5 or 8, else tomorrow) with calendar event 9, or the day
// after an event-25 day if that comes first. nullopt: no such day within 366 days (or no calendar).
std::optional<uint32_t> short_loan_start(const World& w);
// sub_1415708D0 with kind 1 on (y, m): months 6-9 and 3-5 -> 1 January of y + 1, months 1, 2, 10, 11, 12 -> 1 July of y.
uint32_t short_loan_end(uint32_t date);

// The UI's order for a user command (user decision 2026-12-14): the pre-check with the UI's arguments, then run_user_command unchanged.
// Validated: the pre-check allowed it and the command ran (`report`). Rejected: a code other than 1 (0 included); Unsupported: no UI
// argument (a slot index out of range, no slot subject, an unknown 0x12 contract) or an uncovered branch. Rejected and Unsupported run
// nothing: no state change, no draw.
struct ValidatedCommand {
  enum class Kind { Validated, Rejected, Unsupported } kind = Kind::Unsupported;
  PrecheckResult precheck;
  CommandReport report;
  uint32_t player = 0xFFFFFFFFu;  // whom the command is about, as the pre-check was asked
};
ValidatedCommand run_validated_command(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r = nullptr,
                                       pes::competition::Xorshift128* rng = nullptr);

}  // namespace pes::ml
