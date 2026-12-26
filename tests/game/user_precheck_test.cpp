// A7 UP1 (docs/up1-offer-precheck-criteria-2026-12-14.md "Acceptance"): the UI pre-check's decided codes, the last-true-wins order, the
// fail-closed paths, and Team_SquadCountWithLoans' user-club queue term. Pins the static reading (probable); no game capture.
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "ml/calendar.h"
#include "ml/messages.h"
#include "ml/squad.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_tracker.h"
#include "ml/world_save.h"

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
  w.dev.resize(user_n + seller_n);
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

static Contract& held_contract(World& w, uint16_t id) {
  for (Contract& c : w.deals.station.contracts) if (c.id == id) return c;
  std::abort();
}

// The UI's argument for commands 2 / 3: the tracker slot; one single-round negotiation per contract (the producers' shape).
static TrackerSlot slot_of(const std::vector<uint16_t>& ids) {
  TrackerSlot s;
  for (uint16_t id : ids) s.negotiations.push_back(Negotiation{{Round{id, 1}}});
  return s;
}

int main() {
  const MlTables t;  // empty rating tables: position_rating answers 0x46, so MLSetup_PlayerWage is defined (its value is not tested)
  const uint32_t today = make_date(2023, 8, 10);
  // New offers: allowed, then 18 at exactly five list-0 negotiations.
  {
    World w = make_world(today);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).kind == K::Allowed);
    w.deals.lists[0].resize(4);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).code == 1);
    w.deals.lists[0].resize(5);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).code == 18);
    CHECK(offer_precheck(w, t, kCmdOfferTransferB, kTarget, {}).code == 18);
    w.deals.lists[0].resize(6);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).code == 1);  // equality test, as the game
  }
  // 10: a club-less player matches the user club's invalid parent for 0x13, not for 0xB; 12 wins over 10 (last true).
  {
    World w = make_world(today);
    w.players[kTarget].team0 = 0xFFFFFFFFu;
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).code == 1);
    CHECK(offer_precheck(w, t, kCmdOfferTransferB, kTarget, {}).code == 10);
    w.players[kTarget].w13c = 1u << 26;
    CHECK(offer_precheck(w, t, kCmdOfferTransferB, kTarget, {}).code == 12);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).code == 12);
  }
  // 14: loan offer with the contract end within 365 days; no contract: Unsupported.
  {
    World w = make_world(make_date(2024, 6, 30));  // end 30 June 2025 = 365 days later
    CHECK(offer_precheck(w, t, kCmdOfferLoan, kTarget, {}).code == 1);
    w.date = make_date(2024, 7, 1);  // 364 days
    CHECK(offer_precheck(w, t, kCmdOfferLoan, kTarget, {}).code == 14);
    w.players[kTarget].contract_year = 0;
    CHECK(offer_precheck(w, t, kCmdOfferLoan, kTarget, {}).kind == K::Unsupported);
  }
  // 15: short loan; start = the next event-9 day (tomorrow when today has no event 5 / 8); end of kind 1.
  {
    CHECK(short_loan_end(make_date(2023, 8, 20)) == make_date(2024, 1, 1));
    CHECK(short_loan_end(make_date(2024, 1, 20)) == make_date(2024, 7, 1));
    World w = make_world(today);
    CHECK(offer_precheck(w, t, kCmdOfferShortLoan, kTarget, {}).kind == K::Unsupported);  // no event 9 in the calendar
    calendar_add(w, 9, make_date(2023, 8, 20));
    CHECK(short_loan_start(w) == make_date(2023, 8, 20));
    w.players[kTarget].contract_year = 2023;  // end 31 December 2023 < 1 January 2024
    w.players[kTarget].contract_month = 12;
    CHECK(offer_precheck(w, t, kCmdOfferShortLoan, kTarget, {}).code == 15);
    w.players[kTarget].contract_year = 2024;
    w.players[kTarget].contract_month = 1;
    CHECK(offer_precheck(w, t, kCmdOfferShortLoan, kTarget, {}).code == 1);
    World v = make_world(today);
    calendar_add(v, 25, make_date(2023, 8, 12));
    calendar_add(v, 9, make_date(2023, 8, 20));
    CHECK(short_loan_start(v) == make_date(2023, 8, 13));  // the day after an event-25 day comes first
  }
  // Command 3: budgets 4 / 5 at the boundary, 12, the seller at 12 / 11 players, the user squad cap with a queued deal.
  {
    World w = make_world(today);
    const std::vector<uint16_t> ids = add_purchase(w, 1000000, wage_headroom(w));
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 1);
    w.finance.transfer = 999999;
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 4);
    w.finance.transfer = 1000000;
    w.finance.wage -= 1;
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 5);
    w.players[kTarget].w13c = 1u << 26;
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 12);
  }
  {
    World w = make_world(today, 20, 12);
    const std::vector<uint16_t> ids = add_purchase(w, 0, 0);
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 1);
    w.teams[1].roster.pop_back();  // 11 players: 11 - 1 < 11
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 2);
  }
  {
    World w = make_world(today, 39, 12);
    const uint32_t target = 45;
    const std::vector<uint16_t> ids = add_purchase(w, 0, 0, 1, kDateInvalid, kUser, kSeller, target);
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, target, slot_of(ids)).code == 1);  // 39 + 1
    CHECK(squad_count_with_loans(w, w.teams[0], false, true) == 39);
    // An agreed deal queued for a later date makes the 40th: the count includes it, and this purchase would make 41.
    const std::vector<uint16_t> q = add_purchase(w, 0, 0, 4, make_date(2023, 8, 31), kUser, kSeller, 44);
    w.deals.queued.push_back(q);
    CHECK(squad_count_with_loans(w, w.teams[0], false, true) == 40);
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, target, slot_of(ids)).code == 3);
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
  // UP2 command 2 (accepting an incoming offer) for user player 3 (state nibble 3): the UI's slot is the list-1 slot.
  {
    World w = make_world(today);
    const uint32_t mine = 3;
    w.players[mine].w13c = 3;
    Contract in;
    in.kind = kContractTeam; in.subject = kUser; in.player = mine; in.buyer = kSeller; in.fee = 500;
    const uint16_t inc = register_contract(w.deals.station, in, 1);
    const TrackerSlot incoming = slot_of({inc});
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 1);  // a plain incoming offer: no 9
    w.deals.lists[0].resize(5);
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 18);
    w.deals.lists[0].clear();
    // 9: the player is an exchange player of a list-0 TeamContract (he is in the user squad), in the last round ...
    Contract ex;
    ex.kind = kContractTeam; ex.subject = kSeller; ex.player = kTarget; ex.buyer = kUser; ex.members = {mine};
    const uint16_t exid = register_contract(w.deals.station, ex, 1);
    w.deals.lists[0].push_back(slot_of({exid}));
    CHECK(tracker_holds_player(w, mine, 0) && !tracker_holds_player(w, mine, 1));
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 9);
    // ... or in the previous round (back 1) behind a later round without him.
    Contract later = ex;
    later.members.clear();
    const uint16_t lid = register_contract(w.deals.station, later, 1);
    w.deals.lists[0][0].negotiations[0].rounds.push_back(Round{lid, 1});
    CHECK(!tracker_holds_player(w, mine, 0) && tracker_holds_player(w, mine, 1));
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 9);
    // The same TeamContract in list 1 is not looked at for a player of the user squad.
    w.deals.lists[1].push_back(std::move(w.deals.lists[0][0]));
    w.deals.lists[0].clear();
    CHECK(!tracker_holds_player(w, mine, 0) && !tracker_holds_player(w, mine, 1));
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 1);
    // Exchange players in the incoming TeamContract: fail closed (sub_140EE7030 not read).
    Contract inx = in;
    inx.members = {kTarget};
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, slot_of({register_contract(w.deals.station, inx, 1)})).kind == K::Unsupported);
  }
  // UP2 command 2 for an ordinary user-squad player (not state 3, so not "of the user club" for Player_BelongsToUserClub): no 18; the
  // user club's squad - 1 < 11 gives 2 unless the TeamContract pays the fee cap (Contract_TeamPaysFeeCap); the cap needs known entries.
  {
    World w = make_world(today, 12, 12);
    const uint32_t mine = 3;
    Contract in;
    in.kind = kContractTeam; in.subject = kUser; in.player = mine; in.buyer = kSeller; in.fee = 1;
    const TrackerSlot incoming = slot_of({register_contract(w.deals.station, in, 1)});
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).kind == K::Unsupported);  // entries unknown: the cap is not decidable
    w.deals.entries_known = true;
    const std::optional<int32_t> cap = offer_fee_cap(w, t, mine, kUser);
    CHECK(cap.has_value() && *cap > 0);  // the record value branch: positive for a rated player
    w.deals.lists[0].resize(5);
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 1);  // 12 - 1 = 11: allowed; no 18 for this player
    w.teams[0].roster.pop_back();  // 11 - 1 < 11
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == (*cap > 0 && 1 >= *cap ? 1 : 2));
    if (cap && *cap > 0) {
      for (Contract& c : w.deals.station.contracts) c.fee = *cap;  // the fee reaches the cap: no squad test
      CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 1);
      for (Contract& c : w.deals.station.contracts) c.fee = *cap - 1;
      CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, incoming).code == 2);
    }
  }
  // UP2 command 2 with a loan offer: 5 at the wage boundary (headroom - MLSetup_PlayerWage), then 3 with 40 in the user squad.
  {
    World w = make_world(today, 40, 12);
    const uint32_t mine = 3;
    w.players[mine].w13c = 3;
    Contract in;
    in.kind = kContractTeam; in.subject = kUser; in.player = mine; in.buyer = kSeller; in.loan_date = make_date(2024, 6, 30);
    const TrackerSlot loan = slot_of({register_contract(w.deals.station, in, 1)});
    const int32_t wage = offer_wage(w, t.development, mine, kUser);
    w.finance.wage += wage - wage_headroom(w);
    CHECK(wage_headroom(w) == wage);
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, loan).code == 3);  // 40 + 1 > 40 (wins over nothing: wage is exactly covered)
    w.teams[0].roster.pop_back();
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, loan).code == 1);
    w.finance.wage -= 1;
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, loan).code == 5);
    w.teams[0].roster.push_back(39);
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, mine, loan).code == 3);  // 3 is tested after 5: last true wins
  }
  // UP2 command 0x12: 4 at the budget boundary with the last live loaned-in contract's buy-out value, 5 at the wage boundary.
  {
    World w = make_world(today);
    const uint32_t loanee = 2;
    w.players[loanee].w13c = 6;  // state 6: the wage term is the record's wage (+0x15C)
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).kind == K::Unsupported);  // entries unknown
    w.deals.entries_known = true;
    auto add_loan = [&](std::optional<int32_t> value) {
      Contract c;
      c.kind = kContractTeam; c.subject = kSeller; c.player = loanee; c.buyer = kUser; c.loan_date = make_date(2024, 6, 30);
      if (value) { c.buyout.emplace(); c.buyout->value = *value; }
      const uint16_t id = register_contract(w.deals.station, c, 5);
      w.deals.loaned_in.push_back(reference(*find_contract(w.deals.station, id)));
      return id;
    };
    add_loan(300000);
    w.finance.wage += w.players[loanee].wage - wage_headroom(w);
    w.finance.transfer = 300000;
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).code == 1);
    w.finance.transfer = 299999;
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).code == 4);
    add_loan(std::nullopt);  // a later match without the option keeps the earlier value
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).code == 4);
    const uint16_t last = add_loan(200000);  // the last match wins
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).code == 1);
    unregister_contract(w.deals.station, last);  // a dead reference is skipped
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).code == 4);
    w.finance.transfer = 300000;
    w.finance.wage -= 1;
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, {}).code == 5);
    CHECK(offer_precheck(w, t, kCmdExerciseBuyOut, loanee, slot_of({last})).kind == K::Unsupported);
    // run_validated_command: a rejected and an unsupported command change nothing and draw nothing.
    UserCommand c;
    c.id = kCmdExerciseBuyOut;
    c.contract_a = w.deals.station.contracts.front().id;
    pes::competition::Xorshift128 rng;
    rng.s = {1, 2, 3, 4};
    const auto before = save_career(w);
    ValidatedCommand v = run_validated_command(w, t, c, nullptr, &rng);
    CHECK(v.kind == ValidatedCommand::Kind::Rejected && v.precheck.code == 5);
    CHECK(save_career(w) == before && rng.s == (std::array<uint32_t, 4>{1, 2, 3, 4}));
    c.contract_a = kNoContract;
    v = run_validated_command(w, t, c, nullptr, &rng);
    CHECK(v.kind == ValidatedCommand::Kind::Unsupported);
    UserCommand a;
    a.id = kCmdAcceptOffer;
    a.contract_a = 77;  // in no list-1 slot
    v = run_validated_command(w, t, a, nullptr, &rng);
    CHECK(v.kind == ValidatedCommand::Kind::Unsupported);
    CHECK(save_career(w) == before && rng.s == (std::array<uint32_t, 4>{1, 2, 3, 4}));
  }
  // Command 3 with an exchange player (session 146): neither squad size is tested, and his record wage comes free.
  {
    World w = make_world(today);
    const int32_t room = wage_headroom(w);
    const auto ids = add_purchase(w, 0, room + 1000);
    while (w.teams[0].roster.size() < 40) w.teams[0].roster.push_back(0);
    while (w.teams[1].roster.size() > 11) w.teams[1].roster.pop_back();
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).kind == K::Code);
    for (Contract& c : w.deals.station.contracts) if (c.kind == kContractTeam) c.members = {12};
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).kind == K::Allowed);
    for (Contract& c : w.deals.station.contracts) if (c.kind == kContractPlayer) ++c.wage;
    CHECK(offer_precheck(w, t, kCmdAcceptPurchase, kTarget, slot_of(ids)).code == 5);
  }
  // Command 0x14, a renewal offer for user player 3, each rule alone and in the original's order (the last true one counts).
  {
    const uint32_t mine = 3;
    const auto ask = [&](const World& w, const TrackerSlot& slot = {}) { return offer_precheck(w, t, kCmdRenewalOffer, mine, slot).code; };
    World w = make_world(today);
    w.season_start = make_date(2023, 7, 1);
    calendar_add(w, 3, make_date(2024, 1, 1));  // the winter window opens
    calendar_add(w, 6, make_date(2023, 7, 1));
    CHECK(ask(w) == 1);
    Contract ex;  // 9: promised in exchange for another player
    ex.kind = kContractTeam; ex.subject = kSeller; ex.player = kTarget; ex.buyer = kUser; ex.members = {mine};
    w.deals.lists[0].push_back(slot_of({register_contract(w.deals.station, ex, 1)}));
    CHECK(ask(w) == 9);
    w.players[mine].f14a |= 1;  // 7: on loan
    CHECK(ask(w) == 7);
    w.players[mine].w13c |= 1u << 26;  // 12: he retires
    CHECK(ask(w) == 12);
    // 13: his sale is agreed; an offer that only waits for the manager is not.
    Contract sale;
    sale.kind = kContractTeam; sale.subject = kUser; sale.player = mine; sale.buyer = kSeller;
    const uint16_t sold = register_contract(w.deals.station, sale, 1);
    w.deals.lists[1].push_back(slot_of({sold}));
    w.deals.lists[1][0].negotiations[0].rounds[0].kind = 2;
    CHECK(!negotiation_agreed(w, 1, mine) && ask(w) == 12);
    held_contract(w, sold).status = 3;
    CHECK(negotiation_agreed(w, 1, mine) && ask(w) == 13);
    // 16: an offer of his own renewal is open; 22: it is agreed.
    Contract own;
    own.kind = kContractPlayer; own.subject = own.player = mine; own.buyer = kUser;
    const uint16_t renewal = register_contract(w.deals.station, own, 1);
    w.deals.lists[2].push_back(slot_of({renewal}));
    CHECK(ask(w, w.deals.lists[2][0]) == 16);
    held_contract(w, renewal).status = 4;
    CHECK(negotiation_agreed(w, 2, mine) && ask(w, w.deals.lists[2][0]) == 22);
  }
  // 22 for a contract signed since the season began: no renewal before the next window opens.
  {
    const uint32_t mine = 3;
    World w = make_world(make_date(2023, 12, 31));
    w.season_start = make_date(2023, 7, 1);
    calendar_add(w, 3, make_date(2024, 1, 1));
    calendar_add(w, 6, make_date(2023, 7, 1));
    Contract held;
    held.kind = kContractPlayer; held.subject = held.player = mine; held.buyer = kUser; held.status_date = make_date(2023, 8, 1);
    const uint16_t id = register_contract(w.deals.station, held, 5);
    w.deals.entries.push_back(reference(*find_contract(w.deals.station, id)));
    w.deals.entries_known = true;
    CHECK(find_entry(w.deals, mine) != nullptr);
    CHECK(offer_precheck(w, t, kCmdRenewalOffer, mine, {}).code == 22);
    w.date = make_date(2024, 1, 1);
    CHECK(offer_precheck(w, t, kCmdRenewalOffer, mine, {}).code == 1);
    w.date = make_date(2023, 12, 31);
    held_contract(w, id).status_date = make_date(2023, 7, 1);  // the season's first day itself does not bind
    CHECK(offer_precheck(w, t, kCmdRenewalOffer, mine, {}).code == 1);
    held_contract(w, id).status_date = kDateInvalid;
    CHECK(offer_precheck(w, t, kCmdRenewalOffer, mine, {}).code == 1);
  }
  // 0xF: a new offer in open talks; 23 after three times back and forth. Command 4 has no rule of its own.
  {
    World w = make_world(today);
    const auto ids = add_purchase(w, 1000, 10);
    TrackerSlot s = slot_of(ids);
    CHECK(offer_precheck(w, t, kCmdReOffer, kTarget, s).code == 1);
    while (s.negotiations[0].rounds.size() < 6) s.negotiations[0].rounds.push_back(Round{ids[0], 1});
    CHECK(counter_rounds(s, 0) == 2 && offer_precheck(w, t, kCmdReOffer, kTarget, s).code == 1);
    s.negotiations[0].rounds.push_back(Round{ids[0], 1});
    CHECK(counter_rounds(s, 0) == 3 && offer_precheck(w, t, kCmdReOffer, kTarget, s).code == 23);
    CHECK(offer_precheck(w, t, kCmdAcceptRenewal, kTarget, s).code == 1);
    CHECK(offer_precheck(w, t, kCmdReOffer, kTarget, {}).kind == K::Unsupported);
  }
  // The texts of the refusals (the switch at the end of the original's pre-check): every code but 16 has one.
  {
    const World w = make_world(today);
    const auto first = [&](int command, int code) {
      const auto lines = precheck_message(w, command, kTarget, {K::Code, code, {}});
      return lines.empty() ? 0u : lines.front().text;
    };
    for (int code : {2, 3, 4, 5, 7, 9, 10, 12, 13, 14, 15, 17, 18, 19, 20, 21, 22, 23}) CHECK(first(kCmdOfferTransfer, code) != 0);
    CHECK(first(kCmdOfferTransfer, 16) == 0 && first(kCmdOfferTransfer, 1) == 0);
    CHECK(first(kCmdAcceptPurchase, 2) == 18285387 && first(kCmdAcceptOffer, 2) == 2031627);
    CHECK(first(kCmdRenewalOffer, 12) == 17891508 && first(kCmdOfferTransfer, 12) == 18219318);
    CHECK(first(kCmdRenewalOffer, 9) == 17891814 && first(kCmdAcceptOffer, 9) == 18219661);
  }
  // Fail closed.
  {
    World w = make_world(today);
    CHECK(offer_precheck(w, t, 0x12, kTarget, {}).kind == K::Unsupported);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, slot_of({7})).kind == K::Unsupported);
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, 999, {}).code == 0);
    Contract tc;
    tc.kind = kContractTeam; tc.subject = kUser; tc.player = 3; tc.buyer = kSeller; tc.members = {kTarget};
    const uint16_t id = register_contract(w.deals.station, tc, 1);
    CHECK(offer_precheck(w, t, kCmdAcceptOffer, 3, slot_of({id})).kind == K::Unsupported);
    w.deadline_hours = 1;  // too few hours (session 146: the hours are ported; before, this input was refused)
    CHECK(offer_precheck(w, t, kCmdOfferTransfer, kTarget, {}).code == 19);
  }
  std::printf(fails ? "user_precheck: %d failures\n" : "user_precheck: ok\n", fails);
  return fails ? 1 : 0;
}
