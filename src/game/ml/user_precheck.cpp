#include "ml/user_precheck.h"

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/squad.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"

namespace pes::ml {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;

uint32_t day_after(uint32_t d) { return date_from_day_number(day_number(d) + 1); }
uint32_t day_before(uint32_t d) { return date_from_day_number(day_number(d) - 1); }

PrecheckResult unsupported(std::string why) { return {PrecheckResult::Kind::Unsupported, 0, std::move(why)}; }
PrecheckResult result(int code) { return {code == 1 ? PrecheckResult::Kind::Allowed : PrecheckResult::Kind::Code, code, {}}; }

// The game's int arithmetic on budgets: a 32-bit wrap, then the sign test.
bool negative(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)) < 0; }

}  // namespace

std::optional<uint32_t> short_loan_start(const World& w) {
  uint32_t d = w.date;
  if (!calendar_has_event(w, 5, d) && !calendar_has_event(w, 8, d)) d = day_after(d);
  for (int i = 0; i <= 366; ++i) {
    if (calendar_has_event(w, 9, d)) return d;
    if (calendar_has_event(w, 25, day_before(d))) return d;
    d = day_after(d);
  }
  return std::nullopt;  // no event 9 within a year: no calendar, or one this reading does not cover
}

uint32_t short_loan_end(uint32_t date) {
  const int y = date_year(date), m = date_month(date);
  if ((m >= 6 && m <= 9) || (m >= 3 && m <= 5)) return make_date(y + 1, 1, 1);
  return make_date(y, 7, 1);
}

PrecheckResult offer_precheck(const World& w, int command, uint32_t player, const std::vector<uint16_t>& contracts) {
  if (w.renewal_gate_word != 0) return unsupported("EditData +0x1795DBC != 0: the command-limit table (codes 19 / 21) is not read");
  if (player >= w.players.size()) return result(0);
  const Player& p = w.players[player];
  const Team* own = w.user_team();
  const uint32_t parent = own ? own->parent : kNoTeam;  // Team_GetParentClub(user club) = team +0x628
  const bool flag12 = (p.w13c >> 26 & 1) != 0;

  int code = 1;
  switch (command) {
    case kCmdOfferTransfer:
    case kCmdOfferTransferB:
    case kCmdOfferLoan:
    case kCmdOfferShortLoan: {
      if (!contracts.empty()) return unsupported("offer pre-check with contracts (a counter or re-offer) is not read");
      if (w.deals.lists[0].size() == 5) code = 18;  // sub_140EE72F0: 5 - |list 0| == 0
      // 0xB tests the slot-0 team's validity first; 0x13 / 0xC / 0xD compare directly (assembly), so a club-less player matches.
      if (p.team0 == parent && (command != kCmdOfferTransfer || p.team0 != kNoTeam)) code = 10;
      if (command == kCmdOfferLoan) {
        if (p.contract_year == 0) return unsupported("loan offer: a player without a contract (the stored end word is not known)");
        if (days_between(contract_date(p), w.date) < 365) code = 14;
      } else if (command == kCmdOfferShortLoan) {
        const std::optional<uint32_t> start = short_loan_start(w);
        if (!start) return unsupported("short loan: no calendar event 9 within a year (sub_14156ED10)");
        if (date_before(contract_date(p), short_loan_end(*start))) code = 15;
      }
      if (flag12) code = 12;
      return result(code);  // 17 tests a TeamContract status of 1 or 3: none for a new offer
    }
    case kCmdAcceptPurchase: {
      const Contract* tc = nullptr;
      const Contract* pc = nullptr;
      for (uint16_t id : contracts)
        if (const Contract* c = find_contract(w.deals.station, id)) (c->kind == kContractTeam ? tc : pc) = c;
      if (!tc && !pc) return unsupported("accept purchase: no registered contract");
      if (tc && !tc->members.empty()) return unsupported("accept purchase: exchange players (the squad and wage branches are not covered)");
      const bool loan = tc && !is_invalid_date(tc->loan_date);
      if (own && (own->roster.size() + 1 > 40 || squad_count_with_loans(w, *own, false, true) + 1 > 40)) code = 3;
      if (negative(w.finance.transfer, tc ? tc->fee : 0)) code = 4;              // sub_140EECA00 mode 0
      if (!loan && negative(wage_headroom(w), pc ? pc->wage : 0)) code = 5;      // sub_140EEC4F0 mode 0, no exchange
      if (flag12) code = 12;
      if (p.team0 != kNoTeam) {  // the seller side: the player's slot-0 team, whichever it is
        const Team* seller = w.team_of(p.team0);
        if (!seller) return unsupported("accept purchase: the player's slot-0 team is not in the World");
        if (seller->roster.size() - 1 < 11 || squad_count_with_loans(w, *seller, true, false) - 1 < 11) code = 2;
      }
      return result(code);
    }
    default:
      return unsupported("command " + std::to_string(command) + ": its pre-check branch is not ported");
  }
}

}  // namespace pes::ml
