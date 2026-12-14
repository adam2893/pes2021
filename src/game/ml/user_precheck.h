// A7 UP1: the UI's pre-check of a user command (UI_TransferOffer_PreCheck 0x140EE44E0, probable). Criteria and reading:
// docs/up1-offer-precheck-criteria-2026-12-14.md; notes private-reference/t7/up1/notes.md "Session 127 reads". fidelity: behavioural,
// static (Windows decompile with assembly checks; no PS4 pair, no capture).
//
// The game's UI runs this before it lets the user start a command and shows the message of a code other than 1; the dispatcher
// (ml/user_commands.h) never calls it, so nothing here refuses a command. A read-only query for the UI layer and the scripted user.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

struct PrecheckResult {
  enum class Kind { Allowed, Code, Unsupported } kind = Kind::Unsupported;
  int code = 0;        // the game's return: 1 allowed, 0 no player record, else the message code (2, 3, 4, 5, 10, 12, 14, 15, 18)
  std::string reason;  // Unsupported: the unread or uncovered input
};

// `command`: the dispatcher command id (the pre-check's first argument). `player`: a player index. `contracts`: the deal's station ids
// (empty for a new offer 0xB / 0x13 / 0xC / 0xD; the slot's contracts for 3, guess for the UI's argument). Uses w.date as today.
// Covered: new offers 0xB / 0x13 / 0xC / 0xD and command 3 without exchange players; everything else is Unsupported (fail closed).
PrecheckResult offer_precheck(const World& w, int command, uint32_t player, const std::vector<uint16_t>& contracts);

// sub_14156ED10: the first day from today (today itself on a day with event 5 or 8, else tomorrow) with calendar event 9, or the day
// after an event-25 day if that comes first. nullopt: no such day within 366 days (or no calendar).
std::optional<uint32_t> short_loan_start(const World& w);
// sub_1415708D0 with kind 1 on (y, m): months 6-9 and 3-5 -> 1 January of y + 1, months 1, 2, 10, 11, 12 -> 1 July of y.
uint32_t short_loan_end(uint32_t date);

}  // namespace pes::ml
