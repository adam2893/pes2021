// A7 UP1 (docs/up1-offer-precheck-criteria-2026-12-14.md "Acceptance"): the UI pre-check's decided codes, the last-true-wins order, the
// fail-closed paths, and Team_SquadCountWithLoans' user-club queue term. Pins the static reading (probable); no game capture.
#include <cstdio>
#include <vector>

#include "ml/calendar.h"
#include "ml/squad.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_tracker.h"

using namespace pes::ml;
using K = PrecheckResult::Kind;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kSeller = (9u << 14) | 1;
static const uint32_t kTarget = 25;  // a seller player

// User club: players 0..user_n-1; seller: the next seller_n players (target = index 25 needs user_n = 20, seller_n >= 6).
static World make_world(uint32_t today, size_t user_n = 20, size_t seller_n = 12) {
  World w;
  for (auto [h, user] : {std::pair{kUser, true}, std::pair{kSeller, false}}) {
    Team t;
    t.handle = h;
    t.kind = 1;
    t.user = user;
    w.teams.push_back(t);
  }
  w.players.resize(user_n + seller_n);
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    Player& p = w.players[i];
    const bool user = i < user_n;
    p.id30 = 1000 + i;
    p.wage = 1000;
    p.contract_year = 2025;
    p.contract_month = 6;
    p.team0 = user ? kUser : kSeller;
    w.teams[user ? 0 : 1].roster.push_back(i);
  }
  w.manager_club = kUser;
  w.finance.loaded = true;
  w.finance.transfer = 1000000;
  w.finance.wage = 100000;
  w.date = today;
  w.day = day_of_year(today);
  w.calendar.assign(365, CalendarRow{});
  return w;
}

static std::vector<uint16_t> add_purchase(World& w, int32_t fee, int32_t wage, uint8_t status = 1, uint32_t date = kDateInvalid,
                                          uint32_t buyer = kUser, uint32_t seller = kSeller, uint32_t player = kTarget) {
  Contract pc;
  pc.kind = kContractPlayer; pc.subject = player; pc.buyer = buyer; pc.wage = wage;
  Contract tc;
  tc.kind = kContractTeam; tc.subject = seller; tc.player = player; tc.buyer = buyer; tc.fee = fee;
  const uint16_t a = register_contract(w.deals.station, pc, status), b = register_contract(w.deals.station, tc, status);
  for (uint16_t id : {a, b}) for (Contract& c : w.deals.station.contracts) if (c.id == id) c.status_date = date;
  return {a, b};
}

int main() {
  const uint32_t today = make_date(2023, 8, 10);
  // New offers: allowed, then 18 at exactly five list-0 negotiations.
  {
    World w = make_world(today);
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).kind == K::Allowed);
    w.deals.lists[0].resize(4);
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).code == 1);
    w.deals.lists[0].resize(5);
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).code == 18);
    CHECK(offer_precheck(w, kCmdOfferTransferB, kTarget, {}).code == 18);
    w.deals.lists[0].resize(6);
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).code == 1);  // equality test, as the game
  }
  // 10: a club-less player matches the user club's invalid parent for 0x13, not for 0xB; 12 wins over 10 (last true).
  {
    World w = make_world(today);
    w.players[kTarget].team0 = 0xFFFFFFFFu;
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).code == 1);
    CHECK(offer_precheck(w, kCmdOfferTransferB, kTarget, {}).code == 10);
    w.players[kTarget].w13c = 1u << 26;
    CHECK(offer_precheck(w, kCmdOfferTransferB, kTarget, {}).code == 12);
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).code == 12);
  }
  // 14: loan offer with the contract end within 365 days; no contract: Unsupported.
  {
    World w = make_world(make_date(2024, 6, 30));  // end 30 June 2025 = 365 days later
    CHECK(offer_precheck(w, kCmdOfferLoan, kTarget, {}).code == 1);
    w.date = make_date(2024, 7, 1);  // 364 days
    CHECK(offer_precheck(w, kCmdOfferLoan, kTarget, {}).code == 14);
    w.players[kTarget].contract_year = 0;
    CHECK(offer_precheck(w, kCmdOfferLoan, kTarget, {}).kind == K::Unsupported);
  }
  // 15: short loan; start = the next event-9 day (tomorrow when today has no event 5 / 8); end of kind 1.
  {
    CHECK(short_loan_end(make_date(2023, 8, 20)) == make_date(2024, 1, 1));
    CHECK(short_loan_end(make_date(2024, 1, 20)) == make_date(2024, 7, 1));
    World w = make_world(today);
    CHECK(offer_precheck(w, kCmdOfferShortLoan, kTarget, {}).kind == K::Unsupported);  // no event 9 in the calendar
    calendar_add(w, 9, make_date(2023, 8, 20));
    CHECK(short_loan_start(w) == make_date(2023, 8, 20));
    w.players[kTarget].contract_year = 2023;  // end 31 December 2023 < 1 January 2024
    w.players[kTarget].contract_month = 12;
    CHECK(offer_precheck(w, kCmdOfferShortLoan, kTarget, {}).code == 15);
    w.players[kTarget].contract_year = 2024;
    w.players[kTarget].contract_month = 1;
    CHECK(offer_precheck(w, kCmdOfferShortLoan, kTarget, {}).code == 1);
    World v = make_world(today);
    calendar_add(v, 25, make_date(2023, 8, 12));
    calendar_add(v, 9, make_date(2023, 8, 20));
    CHECK(short_loan_start(v) == make_date(2023, 8, 13));  // the day after an event-25 day comes first
  }
  // Command 3: budgets 4 / 5 at the boundary, 12, the seller at 12 / 11 players, the user squad cap with a queued deal.
  {
    World w = make_world(today);
    const std::vector<uint16_t> ids = add_purchase(w, 1000000, wage_headroom(w));
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, ids).code == 1);
    w.finance.transfer = 999999;
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, ids).code == 4);
    w.finance.transfer = 1000000;
    w.finance.wage -= 1;
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, ids).code == 5);
    w.players[kTarget].w13c = 1u << 26;
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, ids).code == 12);
  }
  {
    World w = make_world(today, 20, 12);
    const std::vector<uint16_t> ids = add_purchase(w, 0, 0);
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, ids).code == 1);
    w.teams[1].roster.pop_back();  // 11 players: 11 - 1 < 11
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, ids).code == 2);
  }
  {
    World w = make_world(today, 39, 12);
    const uint32_t target = 45;
    const std::vector<uint16_t> ids = add_purchase(w, 0, 0, 1, kDateInvalid, kUser, kSeller, target);
    CHECK(offer_precheck(w, kCmdAcceptPurchase, target, ids).code == 1);  // 39 + 1
    CHECK(squad_count_with_loans(w, w.teams[0], false, true) == 39);
    // An agreed deal queued for a later date makes the 40th: the count includes it, and this purchase would make 41.
    const std::vector<uint16_t> q = add_purchase(w, 0, 0, 4, make_date(2023, 8, 31), kUser, kSeller, 44);
    w.deals.queued.push_back(q);
    CHECK(squad_count_with_loans(w, w.teams[0], false, true) == 40);
    CHECK(offer_precheck(w, kCmdAcceptPurchase, target, ids).code == 3);
    CHECK(!squad_change_allowed(w, &w.teams[0], 1));
    // Dated before today: no longer counted. A CPU club gets no queue term.
    for (Contract& c : w.deals.station.contracts) if (c.status == 4) c.status_date = make_date(2023, 8, 9);
    CHECK(squad_count_with_loans(w, w.teams[0], false, true) == 39);
    CHECK(squad_count_with_loans(w, w.teams[1], false, true) == 12);
  }
  // A queued sale of a user player lowers the user count; a loan sale is kept with keep_loaned_in.
  {
    World w = make_world(today);
    Contract tc;
    tc.kind = kContractTeam; tc.subject = kUser; tc.player = 3; tc.buyer = kSeller; tc.fee = 1;
    const uint16_t id = register_contract(w.deals.station, tc, 4);
    for (Contract& c : w.deals.station.contracts) c.status_date = make_date(2023, 8, 31);
    w.deals.queued.push_back({id});
    CHECK(squad_count_with_loans(w, w.teams[0], true, false) == 19);
    for (Contract& c : w.deals.station.contracts) c.loan_date = make_date(2024, 6, 30);
    CHECK(squad_count_with_loans(w, w.teams[0], true, true) == 20);
    CHECK(squad_count_with_loans(w, w.teams[0], true, false) == 19);
  }
  // Fail closed.
  {
    World w = make_world(today);
    CHECK(offer_precheck(w, 2, kTarget, {}).kind == K::Unsupported);
    CHECK(offer_precheck(w, 0x12, kTarget, {}).kind == K::Unsupported);
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {7}).kind == K::Unsupported);
    CHECK(offer_precheck(w, kCmdOfferTransfer, 999, {}).code == 0);
    Contract tc;
    tc.kind = kContractTeam; tc.subject = kSeller; tc.player = kTarget; tc.buyer = kUser; tc.members = {12};
    const uint16_t id = register_contract(w.deals.station, tc, 1);
    CHECK(offer_precheck(w, kCmdAcceptPurchase, kTarget, {id}).kind == K::Unsupported);
    w.renewal_gate_word = 1;
    CHECK(offer_precheck(w, kCmdOfferTransfer, kTarget, {}).kind == K::Unsupported);
  }
  std::printf(fails ? "user_precheck: %d failures\n" : "user_precheck: ok\n", fails);
  return fails ? 1 : 0;
}
