#include "ml/user_precheck.h"

#include <algorithm>

#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/deadline_day.h"
#include "ml/messages.h"
#include "ml/squad.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_renewal.h"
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

std::optional<bool> pays_fee_cap(const World& w, const MlTables& t, const Contract* tc) {
  if (!tc || !is_invalid_date(tc->loan_date)) return false;
  const std::optional<int32_t> cap = offer_fee_cap(w, t, uint32_t(tc->player), uint32_t(tc->subject));
  if (!cap) return std::nullopt;
  return *cap > 0 && tc->fee >= *cap;
}

bool leaves_for_nothing(const World& w, const Contract* tc) {
  if (!tc || tc->fee_first > 0 || !tc->members.empty()) return false;
  const auto entry = w.deals.entry_state.find(tc->player);
  return entry != w.deals.entry_state.end() && (entry->second == kEntryRefused || entry->second == kEntryNoRenewal);
}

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

bool tracker_holds_player(const World& w, uint32_t player, size_t back, bool agreed) {
  const Team* own = w.user_team();
  // UserClub_SquadHoldsPlayer(ref, 0, 0): the user club's (kind 3 team's) squad holds the ref; no loan clause with these arguments.
  const bool in_squad = own && std::find(own->roster.begin(), own->roster.end(), player) != own->roster.end();
  for (const TrackerSlot& slot : w.deals.lists[in_squad ? 0 : 1]) {
    const Contract* tc = slot_round_contract(w.deals.station, slot, kContractTeam, back);
    if (tc && (!agreed || tc->status == 4 || tc->status == 5) && team_contract_includes(*tc, player)) return true;
  }
  return false;
}

PrecheckResult offer_precheck(const World& w, const MlTables& t, int command, uint32_t player, const TrackerSlot& slot) {
  if (player >= w.players.size()) return result(0);
  const Player& p = w.players[player];
  const Team* own = w.user_team();
  const uint32_t parent = own ? own->parent : kNoTeam;  // Team_GetParentClub(user club) = team +0x628
  const bool flag12 = (p.w13c >> 26 & 1) != 0;
  // Player_BelongsToUserClub (0x14151F330): state nibble 3; its reserve-link branch needs Team +0x62C, invalid on every vanilla team (as
  // scout/scout_step.cpp reads it).
  const bool belongs = (p.w13c & 0xF) == 3;
  const ContractStation& st = w.deals.station;

  int code = 1;
  uint32_t waiting = 0xFFFFFFFFu;  // code 21: the first player of list 1 with such an offer
  // The transfer deadline day (ml/deadline_day.h). 19: too few hours left. 21: a command that costs hours while list 1 holds an open offer at
  // the release fee, unless the command's own slot is one.
  if (w.deadline_hours != 0) {
    const uint32_t hours = deadline_command_hours(w.deadline_hours, command);
    if (w.deadline_hours < hours) code = 19;
    if (hours != 0) {
      const std::optional<bool> own_slot = pays_fee_cap(w, t, slot_round_contract(st, slot, kContractTeam, 0));
      if (!own_slot) return unsupported("deadline day: the fee cap is not decidable (tracker entries unknown)");
      for (const TrackerSlot& s : w.deals.lists[1]) {
        if (*own_slot) break;
        const Contract* offer = slot_round_contract(st, s, kContractTeam, 0);
        const std::optional<bool> open = offer && offer->status != 2 ? pays_fee_cap(w, t, offer) : false;
        if (!open) return unsupported("deadline day: the fee cap is not decidable (tracker entries unknown)");
        if (*open) { code = 21; waiting = slot_subject(st, s).value_or(waiting); break; }
      }
    }
  }
  const auto result = [&waiting](int c) { return PrecheckResult{c == 1 ? PrecheckResult::Kind::Allowed : PrecheckResult::Kind::Code, c, {}, c == 21 ? waiting : 0xFFFFFFFFu}; };
  switch (command) {
    case kCmdOfferTransfer:
    case kCmdOfferTransferB:
    case kCmdOfferLoan:
    case kCmdOfferShortLoan: {
      if (!slot.negotiations.empty()) return unsupported("offer pre-check with a slot (a counter or re-offer) is not read");
      if (w.deals.lists[0].size() == kMostPurchases) code = 18;  // sub_140EE72F0: 5 - |list 0| == 0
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
      // The pre-check's TeamContract / PlayerContract: 0x140EE2A50(slot, 1 / 0, back 0) (0x140EE44E0 lines 264-272).
      const Contract* tc = slot_round_contract(st, slot, kContractTeam, 0);
      const Contract* pc = slot_round_contract(st, slot, kContractPlayer, 0);
      if (!tc && !pc) return unsupported("accept purchase: no live contract in the slot");
      const bool exchange = tc && !tc->members.empty();  // the squad sizes stay as they are: neither club's is tested
      int32_t wage = pc ? pc->wage : 0;                  // sub_140EEC4F0: the exchange players' record wages come free
      if (tc) for (uint64_t m : tc->members) wage -= w.players[size_t(m)].wage;
      const bool loan = tc && !is_invalid_date(tc->loan_date);
      if (own && !exchange && (own->roster.size() + 1 > 40 || squad_count_with_loans(w, *own, false, true) + 1 > 40)) code = 3;
      if (negative(w.finance.transfer, tc ? tc->fee : 0)) code = 4;              // sub_140EECA00 mode 0
      if (!loan && negative(wage_headroom(w), wage)) code = 5;                   // sub_140EEC4F0 mode 0
      if (flag12) code = 12;
      if (p.team0 != kNoTeam && !exchange) {  // the seller side: the player's slot-0 team, whichever it is
        const Team* seller = w.team_of(p.team0);
        if (!seller) return unsupported("accept purchase: the player's slot-0 team is not in the World");
        if (seller->roster.size() - 1 < 11 || squad_count_with_loans(w, *seller, true, false) - 1 < 11) code = 2;
      }
      return result(code);
    }
    case kCmdAcceptOffer: {
      if (!own) return unsupported("accept offer: no user club");
      if (belongs && w.deals.lists[0].size() == kMostPurchases) code = 18;  // command 2 with a player of the user club, outside the mask 0xA7820
      if (tracker_holds_player(w, player, 0) || tracker_holds_player(w, player, 1)) code = 9;
      const Contract* tc = slot_round_contract(st, slot, kContractTeam, 0);
      if (tc && !tc->members.empty()) return unsupported("accept offer: an incoming offer with exchange players is not covered");
      if (belongs) {  // LABEL_235
        if (tc && !is_invalid_date(tc->loan_date)) {  // v153
          if (negative(wage_headroom(w), offer_wage(w, t.development, player, own->handle))) code = 5;  // sub_140EEC4F0(0, empty, player)
          if (own->roster.size() + 1 > 40 || squad_count_with_loans(w, *own, false, true) + 1 > 40) code = 3;
        }
        return result(code);
      }
      const std::optional<bool> pays_cap = pays_fee_cap(w, t, tc);
      if (!pays_cap) return unsupported("accept offer: the fee cap is not decidable (tracker entries unknown)");
      // LABEL_230 / 217: the user club's squad would drop below 12.
      if (!*pays_cap && (own->roster.size() - 1 < 11 || squad_count_with_loans(w, *own, true, false) - 1 < 11)) code = 2;
      return result(code);
    }
    case kCmdExerciseBuyOut: {
      if (!slot.negotiations.empty()) return unsupported("buy-out pre-check with a slot: the UI passes an empty vector");
      if (!own) return unsupported("buy-out: no user club");
      if (!w.deals.entries_known) return unsupported("buy-out: the tracker's loaned-in contracts are unknown (a World loaded from a dump)");
      // UserFinance_BudgetAfterBuyOut (0x140EECBD0) mode 0: the BuyOutOption value of the LAST live loaned-in TeamContract of the player
      // (no break; a later match without the option keeps the earlier value).
      int32_t value = 0;
      for (const ContractRef& ref : w.deals.loaned_in)
        if (const Contract* c = live(st, ref); c && c->player == player && c->buyout) value = c->buyout->value;
      if (negative(w.finance.transfer, value)) code = 4;
      if (negative(wage_headroom(w), offer_wage(w, t.development, player, own->handle))) code = 5;  // sub_140EEC4F0(0, empty, player)
      return result(code);
    }
    case kCmdRenewalOffer: {
      if (tracker_holds_player(w, player, 0) || tracker_holds_player(w, player, 1)) code = 9;
      if (on_loan(p)) code = 7;
      if (flag12) code = 12;
      if (negotiation_agreed(w, 0, player) || negotiation_agreed(w, 1, player)) code = 13;
      if (const Contract* pc = slot_round_contract(st, slot, kContractPlayer, 0); pc && (pc->status == 1 || pc->status == 3)) code = 16;
      if (negotiation_agreed(w, 2, player)) code = 22;
      // A contract signed after the season's first day is not renewed before the next transfer window opens.
      if (const Contract* held = find_entry(w.deals, player); held && !is_invalid_date(held->status_date) && date_before(w.season_start, held->status_date)) {
        const std::optional<uint32_t> start = next_window_start(w, held->status_date);
        if (!start) return unsupported("renewal offer: no calendar events 3 and 6 (Calendar_NextWindowStart)");
        if (date_before(w.date, *start)) code = 22;
      }
      return result(code);
    }
    case kCmdAcceptRenewal:
      return result(code);  // the deadline day alone
    case kCmdRelease: {
      if (!own) return unsupported("release: no user club");
      if (tracker_holds_player(w, player, 0) || tracker_holds_player(w, player, 1)) code = 9;
      if (own->roster.size() - 1 < 11 || squad_count_with_loans(w, *own, true, false) - 1 < 11) code = 2;
      if (on_loan(p)) code = 7;
      return result(code);
    }
    case kCmdSignYouth: {
      if (!own) return unsupported("sign: no user club");
      if (w.deals.lists[0].size() == kMostPurchases) return result(18);   // the menu's own test, before all others (0x140CC5A10)
      if (flag12) code = 12;
      if (own->roster.size() + 1 > 40 || squad_count_with_loans(w, *own, false, true) + 1 > 40) code = 3;
      if (negative(wage_headroom(w), offer_wage(w, t.development, player, own->handle))) code = 5;   // sub_140EEC4F0(0, empty, player)
      return result(code);
    }
    case kCmdReOffer:
    case kCmdRenewalReOffer: {
      const Contract* tc = slot_round_contract(st, slot, kContractTeam, 0);
      const Contract* last = tc ? tc : slot_round_contract(st, slot, kContractPlayer, 0);
      if (!last || !own) return unsupported("new offer in open talks: no user club or no live contract in the slot");
      if (counter_rounds(slot, last->buyer == own->handle ? 0 : 1) >= 3) code = 23;
      return result(code);
    }
    default:
      return unsupported("command " + std::to_string(command) + ": its pre-check branch is not ported");
  }
}

std::optional<std::string> not_offered(const World& w, int command, uint32_t player, const TrackerSlot& slot) {
  if (player >= w.players.size()) return std::nullopt;  // the pre-check's code 0
  const Player& p = w.players[player];
  const ContractStation& st = w.deals.station;
  const Team* own = w.user_team();
  const auto ours = [own](uint64_t i) { return own && std::find(own->roster.begin(), own->roster.end(), i) != own->roster.end(); };
  // Talks of the manager about him in this list, these included, that are agreed and wait for their day.
  const auto agreed = [&](size_t list) {
    return std::any_of(w.deals.lists[list].begin(), w.deals.lists[list].end(), [&](const TrackerSlot& s) {
      if (slot_subject(st, s) != player) return false;
      for (const int kind : {kContractTeam, kContractPlayer})
        if (const Contract* c = slot_round_contract(st, s, kind, 0); c && c->status == 4 && (list != 0 || c->buyer == w.manager_club)) return true;
      return false;
    });
  };
  const Contract* tc = slot_round_contract(st, slot, kContractTeam, 0);
  const bool sale = tc ? tc->buyer != w.manager_club : command == kCmdAcceptOffer;
  switch (command) {
    case kCmdOfferTransfer:
    case kCmdOfferTransferB:
    case kCmdOfferLoan:
    case kCmdOfferShortLoan: {
      const auto& buying = w.deals.lists[0];
      if (std::any_of(buying.begin(), buying.end(), [&](const TrackerSlot& s) { return slot_subject(st, s) == player; })) return "talks about him are open already";
      if (tracker_holds_player(w, player, 0) || tracker_holds_player(w, player, 1)) return "he is offered in exchange in other talks";
      if (negotiation_alive(w, 0, player)) return "talks about him have only just ended; ask again after the next stop";
      if (!first_window_open(w, w.date).value_or(true)) return "this career has no transfers in its first window";
      if ((p.w13c & 0x30) && !(on_loan(p) && ours(player))) return "he has only just moved or is about to move";
      if (p.age >= 45) return "he is too old for a new contract";
      return std::nullopt;
    }
    case kCmdAcceptPurchase:
    case kCmdAcceptOffer:
    case kCmdReOffer:
      if (sale) {
        if (negotiation_agreed(w, 0, player)) return "his purchase is agreed and waits for its day";
        if (!ours(player) && !in_youth_pool(p)) return "he is not your player any more";
        if (agreed(1)) return "his move to another club is agreed already";
        return std::nullopt;
      }
      if (ours(player) && (!on_loan(p) || (tc && !is_invalid_date(tc->loan_date)))) return "he plays for you already";
      if (agreed(0)) return "his move to your club is agreed already";
      // The deal's settlement takes a registered loan from the same club for his stay with us (run_user_command, ExecuteDeal_B): he would not come.
      if (command == kCmdAcceptPurchase && tc && is_invalid_date(tc->loan_date) && !ours(player) &&
          std::any_of(st.contracts.begin(), st.contracts.end(), [&](const Contract& c) {
            return c.id != tc->id && c.kind == kContractTeam && !is_invalid_date(c.loan_date) && c.player == player && c.buyer == tc->buyer && c.subject == tc->subject;
          }))
        return "end the talks about borrowing him first; he can be bought from the next day on";
      if (command == kCmdAcceptPurchase && tc && !std::all_of(tc->members.begin(), tc->members.end(), ours)) return "a player you give in exchange is not yours any more";
      return std::nullopt;
    case kCmdRelease: return ours(player) ? std::nullopt : std::optional<std::string>("he is not your player");
    case kCmdSignYouth:
      if (!in_youth_pool(p)) return "he is not in your youth team";
      if (negotiation_agreed(w, 0, player)) return "he joins the first team already";
      return std::nullopt;
    default:
      return std::nullopt;
  }
}

std::vector<TextLine> precheck_message(const World& w, int command, uint32_t player, const PrecheckResult& r) {
  using Kind = TextValue::Kind;
  const bool youth = player < w.players.size() && (w.players[player].w13c & 0xF) == 3;  // as in offer_precheck; he is only tested when lent out
  const auto named = [&w](uint32_t i) { return i < w.players.size() ? TextValue{Kind::Player, uint64_t(w.players[i].id30) << 32 | i} : TextValue{}; };
  switch (r.code) {
    case 2:
      if (command == kCmdAcceptPurchase) return {{18285387, {}}};
      return {{2031627, {}}, {2031676, {{Kind::Number, 11}}}, {2031726, {}}};
    case 3:
      if (youth) return {{17891694, {}}, {17891695, {}}};
      return {{18087990, {}}};
    case 4: return {{17891542, {}}};
    case 5:
      if (youth) return {{17891696, {}}};
      return {{17891543, {{Kind::Text, 3342504}}}};  // "Annual salary", the unit of the default setting (0x1415684D0)
    case 7: return {{17891509, {}}};
    case 9: return {{command == kCmdAcceptRenewal || command == kCmdRenewalOffer ? 17891814u : 18219661u, {}}};
    case 10: return {{18219678, {}}};
    case 12: return {{command == kCmdRenewalOffer ? 17891508u : 18219318u, {}}};
    case 13: return {{17891507, {}}};
    case 14:
    case 15: return {{17891514, {}}};
    case 17: return {{2031699, {}}};
    case 18: return {{17891425, {{Kind::Number, 5}, {Kind::Number, 6}}}};
    case 19: return {{17891592, {}}};
    case 20: return {{17891426, {}}};
    case 21: return {{17891698, {named(r.other)}}};
    case 22: return {{17891451, {{Kind::Date, next_window_start(w, w.date).value_or(kDateInvalid)}}}};
    case 23: return {{18219679, {}}};
    default: return {};
  }
}

PrecheckResult reoffer_precheck(const World& w, const MlTables& t, const ReOffer& o) {
  const int command = o.list == 2 ? kCmdRenewalReOffer : kCmdReOffer;
  if (o.list < 0 || o.list > 2 || o.slot >= w.deals.lists[size_t(o.list)].size()) return unsupported("no UI argument: no such tracker slot");
  const TrackerSlot& slot = w.deals.lists[size_t(o.list)][o.slot];
  const std::optional<uint32_t> player = slot_subject(w.deals.station, slot);
  if (!player) return unsupported("no UI argument: the slot has no subject player");
  if (auto why = not_offered(w, command, *player, slot)) return {PrecheckResult::Kind::NotOffered, 0, std::move(*why)};
  return offer_precheck(w, t, command, *player, slot);
}

ValidatedCommand check_command(const World& w, const MlTables& t, const UserCommand& cmd) {
  ValidatedCommand v;
  const TrackerSlot none;
  const TrackerSlot* slot = &none;
  uint32_t player = cmd.player;
  if (cmd.id == kCmdAcceptPurchase || cmd.id == kCmdAcceptOffer || cmd.id == kCmdAcceptRenewal) {
    // sub_140CC5260 / sub_140CC4730: list 0 (screen mode 8) or 1 (modes 10, 7); the slot whose subject is the screen's player. Command 3
    // names its slot (+24); commands 2 and 4 are located by their contracts (the slot of list 1 or 2 holding contract_a or contract_b).
    const auto& list = w.deals.lists[cmd.id == kCmdAcceptPurchase ? 0 : cmd.id == kCmdAcceptOffer ? 1 : 2];
    size_t index = cmd.slot;
    if (cmd.id != kCmdAcceptPurchase) {
      auto holds = [&](const TrackerSlot& s) {
        for (const Negotiation& n : s.negotiations)
          for (const Round& rd : n.rounds)
            if (rd.contract != kNoContract && (rd.contract == cmd.contract_a || rd.contract == cmd.contract_b)) return true;
        return false;
      };
      index = size_t(std::find_if(list.begin(), list.end(), holds) - list.begin());
    }
    if (index >= list.size()) { v.precheck = unsupported("no UI argument: no such tracker slot"); return v; }
    slot = &list[index];
    const std::optional<uint32_t> subject = slot_subject(w.deals.station, *slot);
    if (!subject) { v.precheck = unsupported("no UI argument: the slot has no subject player"); return v; }
    player = *subject;
  } else if (cmd.id == kCmdRenewalOffer) {
    for (const TrackerSlot& s : w.deals.lists[2])
      if (slot_subject(w.deals.station, s) == player) { slot = &s; break; }
  } else if (cmd.id == kCmdExerciseBuyOut) {
    const Contract* c = find_contract(w.deals.station, cmd.contract_a);
    if (!c || c->kind != kContractTeam) { v.precheck = unsupported("no UI argument: contract_a is not a registered TeamContract"); return v; }
    player = c->player;  // the screen's player (UI object +0x100)
  }
  v.player = player;
  if (auto why = not_offered(w, cmd.id, player, *slot)) v.precheck = {PrecheckResult::Kind::NotOffered, 0, std::move(*why)};
  else v.precheck = offer_precheck(w, t, cmd.id, player, *slot);
  if (v.precheck.kind != PrecheckResult::Kind::Unsupported) v.kind = ValidatedCommand::Kind::Rejected;
  if (v.precheck.kind == PrecheckResult::Kind::Allowed) v.kind = ValidatedCommand::Kind::Validated;
  return v;
}

ValidatedCommand run_validated_command(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r,
                                       pes::competition::Xorshift128* rng) {
  ValidatedCommand v = check_command(w, t, cmd);
  if (v.kind == ValidatedCommand::Kind::Validated) v.report = run_user_command(w, t, cmd, r, rng);
  return v;
}

}  // namespace pes::ml
