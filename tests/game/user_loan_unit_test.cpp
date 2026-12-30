// A7 path L, internal tests (docs/a7-path-l-criteria-2026-12-12.md section 3; no game data). They pin the port's static reading (sessions
// 117 / 118, probable) and the outcome of probe 102's one run; they do not verify the game.
//   A3  acceptance of a loan with an enabled buy-out (UI form: the TeamContract answered only): pure loan move (loan bit, loan end,
//       +0x160 the seller, contract and wage unchanged), ledger kind 2, budget charged, the held PlayerContract status 4 with an invalid
//       date and not executed, the loan TeamContract activated (status 5) by the station step. An unticked loan (no option) likewise.
//   A4  exercise: every precondition failure and every port fail-closed state changes nothing; success on a window-end day (executed
//       at once, probe 102's order) and on a closed-window day (the mode-1 queue, executed on the next window start); a refused answer
//       changes nothing beyond the flag, the new contract and the slot. No draw in any case.
//   A5  save / resume after the acceptance, after the exercise (queued) and after the execution: the resumed run equals the straight run.
//   L5  expiry without an exercise: the held PlayerContract status 7 at the loan return, unregistered by the station step.
#include <cstdio>
#include <optional>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/user_commands.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kSeller = (9u << 14) | 1, kOther = (11u << 14) | 2;
static const uint32_t kTarget = 25;  // the seller's player the user loans
static const int32_t kLoanFee = 57374, kValue = 321294, kHeldWage = 55047, kHeldOffer = 528661;  // probe 102's amounts
static const uint32_t kLoanEnd = make_date(2024, 6, 30), kHeldEnd = make_date(2025, 8, 31);

// User club (index 0, players 0..19), seller (index 1, players 20..29), a third club. Window events 3 (1 July), 5 (31 August), 6 (1 January),
// 8 (31 January); season month 7.
static World make_world(uint32_t today) {
  World w;
  for (auto [h, user] : {std::pair{kUser, true}, std::pair{kSeller, false}, std::pair{kOther, false}}) {
    Team t;
    t.handle = h;
    t.kind = 1;
    t.user = user;
    w.teams.push_back(t);
  }
  w.players.resize(30);
  w.dev.resize(30);
  for (uint32_t i = 0; i < 30; ++i) {
    Player& p = w.players[i];
    const bool user = i < 20;
    p.id30 = 1000 + i;
    p.age = 26;
    p.wage = 1000;
    p.contract_year = 2027;
    p.contract_month = 8;
    p.team0 = user ? kUser : kSeller;
    w.teams[user ? 0 : 1].roster.push_back(i);
    w.dev[i].f[0] = 5;
    if (user) w.squad_meter.insert(i, 50);
  }
  w.manager_club = kUser;
  w.finance.loaded = true;
  w.finance.transfer = 1000000;
  w.finance.wage = 100000;
  w.season_month = 7;  // the summer window (event 3, 1 July) inside the season
  w.year = 2023;
  w.date = today;
  w.day = day_of_year(today);
  w.calendar.assign(365, CalendarRow{});
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2023, 1, 1));
  calendar_add(w, 8, make_date(2023, 1, 31));
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2024, 1, 1));
  calendar_add(w, 8, make_date(2024, 1, 31));
  return w;
}

struct Loan { uint16_t pc = kNoContract, tc = kNoContract, rival = kNoContract; };
// An agreed loan in list 0 slot 0, as after the CPU's answers: the held PlayerContract (when `enabled`) then the loan TeamContract, each with
// rounds {kind 1, kind 2} and status 3; a rival club's negotiation on the same player in slot 1.
static Loan add_loan(World& w, bool enabled) {
  Loan l;
  if (enabled) {
    Contract pc;
    pc.kind = kContractPlayer; pc.subject = kTarget; pc.buyer = kUser; pc.wage = kHeldWage; pc.end = kHeldEnd; pc.offer_value = kHeldOffer;
    l.pc = register_contract(w.deals.station, pc, 3);
  }
  Contract tc;
  tc.kind = kContractTeam; tc.subject = kSeller; tc.player = kTarget; tc.buyer = kUser; tc.fee = tc.fee_first = kLoanFee; tc.loan_date = kLoanEnd;
  if (enabled) tc.buyout = Contract::BuyOut{kValue, kHeldEnd, kHeldWage, kHeldOffer, 0, l.pc};
  l.tc = register_contract(w.deals.station, tc, 3);
  Contract rv;
  rv.kind = kContractPlayer; rv.subject = kTarget; rv.buyer = kOther; rv.wage = 4000; rv.end = kHeldEnd;
  l.rival = register_contract(w.deals.station, rv, 1);
  TrackerSlot s;
  if (enabled) s.negotiations.push_back(Negotiation{{{l.pc, 1, kDateInvalid, kDateInvalid}, {l.pc, 2, kDateInvalid, kDateInvalid}}});
  s.negotiations.push_back(Negotiation{{{l.tc, 1, kDateInvalid, kDateInvalid}, {l.tc, 2, kDateInvalid, kDateInvalid}}});
  w.deals.lists[0].push_back(s);
  w.deals.lists[0].push_back(TrackerSlot{{Negotiation{{{l.rival, 2, kDateInvalid, kDateInvalid}}}}});
  return l;
}
static UserCommand accept_loan(const Loan& l) { return {{}, kCmdAcceptPurchase, l.tc, kNoContract, 0}; }
static UserCommand exercise(uint16_t id) { UserCommand c; c.id = kCmdExerciseBuyOut; c.contract_a = id; return c; }
static const Contract* C(const World& w, uint16_t id) { return find_contract(w.deals.station, id); }
static bool in_roster(const World& w, size_t team, uint32_t p) {
  for (uint32_t x : w.teams[team].roster) if (x == p) return true;
  return false;
}
static std::vector<std::pair<std::string, std::string>> snap(const World& w, const Xorshift128& r) { return world_state::snapshot(w, r); }
static bool same_rng(const Xorshift128& a, const Xorshift128& b) { return a.s == b.s; }

// The accepted loan on 31 August 2023 (D = today), executed; then the station step (status 5) and the next day's tracker step (slot cleared).
static World loan_in_force(Loan& l, bool enabled = true) {
  World w = make_world(make_date(2023, 8, 31));
  const MlTables t;
  l = add_loan(w, enabled);
  const CommandReport rep = run_user_command(w, t, accept_loan(l));
  if (rep.result != CommandResult::Done || !rep.executed) {
    std::printf("loan_in_force: acceptance not executed\n");
    for (const auto& s : rep.issues) std::printf("  issue: %s\n", s.c_str());
  }
  station_daily_step(w.deals, w.date);
  tracker_daily_step(w.deals, make_date(2023, 9, 1), false);
  return w;
}

int main() {
  const MlTables t;
  const Xorshift128 rng0{{0x12345678u, 0x9abcdef0u, 0x0badf00du, 0xdeadbeefu}};
  {  // A3: enabled buy-out, accepted on 31 August (event 5: D = today)
    World w = make_world(make_date(2023, 8, 31));
    const Loan l = add_loan(w, true);
    DealsReport r;
    const CommandReport rep = run_user_command(w, t, accept_loan(l), &r);
    CHECK(rep.result == CommandResult::Done && rep.executed && rep.activation == w.date);
    if (!rep.executed) {
      std::printf("  A3: result %d activation %08x date %08x issues %zu\n", int(rep.result), rep.activation, w.date, rep.issues.size());
      for (const auto& s : rep.issues) std::printf("  issue: %s\n", s.c_str());
    }
    CHECK(C(w, l.tc)->status == 4 && C(w, l.tc)->status_date == w.date);
    CHECK(C(w, l.pc)->status == 4 && C(w, l.pc)->status_date == kDateInvalid);  // held: PostDeal_B's invalid date
    CHECK(C(w, l.rival)->status == 1);  // another slot: PostDeal_B closes only its own slot (0x140EF73D0, session 128)
    const Player& p = w.players[kTarget];
    CHECK(in_roster(w, 0, kTarget) && !in_roster(w, 1, kTarget) && p.team0 == kUser);
    CHECK(on_loan(p) && p.loan_end == kLoanEnd && p.loan_owner == kSeller && p.wage == 1000 && p.contract_year == 2027 && p.contract_month == 8);
    CHECK(w.finance.transfer == 1000000 - kLoanFee && w.finance.last_fee == -kLoanFee);
    CHECK(w.finance.ledger.size() == 1 && w.finance.ledger[0].kind == 2 && w.finance.ledger[0].amount == -kLoanFee);
    bool reserved = false;
    for (const auto& e : w.finance.pending) reserved = reserved || (e.ref >> 32) != 0;
    CHECK(!reserved && w.finance.wage_commit == 0);  // the held PlayerContract was neither answered nor executed
    CHECK(w.deals.queued.empty());
    station_daily_step(w.deals, w.date);
    CHECK(C(w, l.tc)->status == 5 && C(w, l.pc)->status == 4);  // the held contract never activates
    station_daily_step(w.deals, make_date(2023, 12, 31));
    CHECK(C(w, l.pc) && C(w, l.pc)->status == 4);
  }
  {  // A3: an unticked loan (one TeamContract, no option)
    World w = make_world(make_date(2023, 8, 31));
    const Loan l = add_loan(w, false);
    const CommandReport rep = run_user_command(w, t, accept_loan(l));
    CHECK(rep.result == CommandResult::Done && rep.executed && on_loan(w.players[kTarget]) && w.players[kTarget].loan_end == kLoanEnd);
  }
  {  // A3: the loan form on a TeamContract without a loan date is Invalid
    World w = make_world(make_date(2023, 8, 31));
    Loan l = add_loan(w, false);
    for (Contract& c : w.deals.station.contracts) if (c.id == l.tc) c.loan_date = kDateInvalid;
    const auto s0 = snap(w, rng0);
    CHECK(run_user_command(w, t, accept_loan(l)).result == CommandResult::Invalid && snap(w, rng0) == s0);
  }
  {  // A4: precondition failures (Invalid) and port fail-closed states (Unsupported): nothing changes, nothing is drawn
    World w = make_world(make_date(2023, 8, 31));
    Loan l = add_loan(w, true);
    Xorshift128 rng = rng0;
    auto unchanged = [&](const UserCommand& c, CommandResult want) {
      const auto s0 = snap(w, rng0);
      const CommandReport rep = run_user_command(w, t, c, nullptr, &rng);
      CHECK(rep.result == want && snap(w, rng0) == s0 && same_rng(rng, rng0));
      if (rep.result != want) for (const auto& s : rep.issues) std::printf("  issue: %s\n", s.c_str());
    };
    unchanged(exercise(kNoContract), CommandResult::Invalid);
    unchanged(exercise(200), CommandResult::Invalid);
    unchanged(exercise(l.pc), CommandResult::Invalid);  // not a TeamContract
    unchanged(exercise(l.tc), CommandResult::Invalid);  // the player is still the seller's
    run_user_command(w, t, accept_loan(l));
    unchanged(exercise(l.tc), CommandResult::Unsupported);  // accepted, not yet in force
    station_daily_step(w.deals, w.date);
    {  // in force, its slot still open, and a second negotiation with the same seller: the answer goes to the buy-out's own slot, since the
       // tracker compares the registered contract (Negotiation_SameSubject 0x140F77B80; session 146)
      World o = w;
      Contract other;
      other.kind = kContractTeam; other.subject = kSeller; other.player = kTarget + 1; other.buyer = kUser; other.fee = other.fee_first = 5;
      const uint16_t oid = register_contract(o.deals.station, other, 1);
      o.deals.lists[0].insert(o.deals.lists[0].begin(), TrackerSlot{{Negotiation{{{oid, 1, o.date, make_date(2023, 9, 3)}}}}});
      const size_t slots = o.deals.lists[0].size();
      Xorshift128 g = rng0;
      const CommandReport rep = run_user_command(o, t, exercise(l.tc), nullptr, &g);
      CHECK(rep.result == CommandResult::Done && rep.contracts.size() == 1 && same_rng(g, rng0) && o.deals.lists[0].size() == slots + 1);
      const auto& first = o.deals.lists[0].front().negotiations;
      CHECK(first.size() == 1 && first[0].rounds.size() == 1 && first[0].rounds[0].contract == oid && C(o, oid)->status == 1);
      if (rep.contracts.size() == 1) CHECK(o.deals.lists[0].back().negotiations[0].rounds.back().contract == rep.contracts[0]);
    }
    tracker_daily_step(w.deals, make_date(2023, 9, 1), false);
    w.date = make_date(2023, 9, 1);
    {
      const auto s0 = snap(w, rng0);
      CHECK(run_user_command(w, t, exercise(l.tc), nullptr, nullptr).result == CommandResult::Unsupported && snap(w, rng0) == s0);
    }
    World u;
    Loan lu;
    u = loan_in_force(lu, false);  // an unticked loan in force: no BuyOutOption
    const auto su = snap(u, rng0);
    CHECK(run_user_command(u, t, exercise(lu.tc), nullptr, &rng).result == CommandResult::Invalid && snap(u, rng0) == su);
  }
  {  // A4 success on 31 January 2024 (event 8: D = today): executed at once
    Loan l;
    World w = loan_in_force(l);
    w.date = make_date(2024, 1, 31);
    w.day = day_of_year(w.date);
    Xorshift128 rng = rng0;
    DealsReport r;
    const int32_t budget = w.finance.transfer;
    const CommandReport rep = run_user_command(w, t, exercise(l.tc), &r, &rng);
    for (const auto& s : rep.issues) std::printf("  issue: %s\n", s.c_str());
    CHECK(rep.result == CommandResult::Done && rep.executed && rep.activation == w.date && rep.contracts.size() == 1);
    CHECK(same_rng(rng, rng0));  // AnswerGuard accepts: no draw
    CHECK(r.answers.size() == 1 && r.answers[0].outcome == 3 && !r.answers[0].drew);
    CHECK(C(w, l.tc)->buyout->byte_10 == 1 && C(w, l.tc)->status == 5);
    if (rep.contracts.size() == 1) {
      const uint16_t nid = rep.contracts[0];
      const Contract* n = C(w, nid);
      CHECK(n && n->kind == kContractTeam && n->fee == kValue && n->fee_first == kValue && is_invalid_date(n->loan_date) && !n->buyout &&
            n->buyer == kUser && n->subject == kSeller && n->player == kTarget && n->status == 4 && n->status_date == w.date);
      CHECK(C(w, l.pc)->status == 4 && C(w, l.pc)->status_date == w.date);
      // the loan's slot is gone; the rival's (status 1, no round dates) stays; the exercise's slot is appended
      CHECK(w.deals.lists[0].size() == 2 && w.deals.lists[0].back().negotiations.size() == 2);
      if (w.deals.lists[0].size() == 2 && w.deals.lists[0].back().negotiations.size() == 2) {
        const auto& a = w.deals.lists[0].back().negotiations[0].rounds;
        const auto& b = w.deals.lists[0].back().negotiations[1].rounds;
        CHECK(a.size() == 2 && a[0].contract == nid && a[0].kind == 1 && a[0].date_a == w.date && a[0].date_b == w.date && a[1].contract == nid &&
              a[1].kind == 2 && a[1].date_b == w.date);
        CHECK(b.size() == 1 && b[0].contract == l.pc && b[0].kind == 1 && b[0].date_a == w.date && b[0].date_b == w.date);
      }
    }
    // PostDeal_A's finance: TeamContract (ledger kind 1, budget, last fee), PlayerContract (the loaned player's wage reserved)
    CHECK(w.finance.transfer == budget - kValue && w.finance.last_fee == -kValue);
    CHECK(w.finance.ledger.size() == 2 && w.finance.ledger[1].kind == 1 && w.finance.ledger[1].amount == -kValue);
    int reserved = 0;
    for (const auto& e : w.finance.pending) if ((e.ref >> 32) != 0) { ++reserved; CHECK(uint32_t(e.ref) == kTarget && e.amount == kHeldWage); }
    CHECK(reserved == 1);  // not freed by ExecuteDeal_B (probe 102: present on 1 January 2023)
    // ExecuteDeal_B: loan cleared, the held contract's terms, no squad change, +0x160 kept
    const Player& p = w.players[kTarget];
    CHECK(!on_loan(p) && p.loan_end == 0 && p.wage == kHeldWage && p.contract_year == 2025 && p.contract_month == 8 && has_offer_value_flag(p));
    CHECK(in_roster(w, 0, kTarget) && p.team0 == kUser && p.loan_owner == kSeller);
    bool m9 = false, m17 = false;
    for (auto [m, a] : r.station_messages) { m9 = m9 || m == kMsgDealList1; m17 = m17 || m == kMsgUserBuyout; }
    CHECK(m9 && m17);
    // a second exercise of the same loan: the player is no longer on loan, but the checks pass (the game has no guard either; the
    // UI's gate is not read), so the port refuses it once the seller has agreed
    const auto s1 = snap(w, rng0);
    CHECK(run_user_command(w, t, exercise(l.tc), nullptr, &rng).result == CommandResult::Unsupported && snap(w, rng0) == s1);
  }
  {  // A4 success on 2 September 2023 (window closed: D = 1 January 2024): queued in mode 1, executed on D; A5 save / resume at each stage
    Loan l;
    World w = loan_in_force(l);
    w.date = make_date(2023, 9, 2);
    w.day = day_of_year(w.date);
    Xorshift128 rng = rng0;
    const World before = w;
    const CommandReport rep = run_user_command(w, t, exercise(l.tc), nullptr, &rng);
    CHECK(rep.result == CommandResult::Done && !rep.executed && rep.activation == make_date(2024, 1, 1) && w.deals.queued_b.size() == 1);
    CHECK(on_loan(w.players[kTarget]) && w.players[kTarget].wage == 1000 && same_rng(rng, rng0));
    // A5: career saves before the exercise, after it (queued); the resumed runs equal the straight run
    const WorldSave b0 = load_world(save_career(before));
    CHECK(snap(b0.world, rng0) == snap(before, rng0));
    World resumed = b0.world;
    Xorshift128 rng2 = rng0;
    CHECK(run_user_command(resumed, t, exercise(l.tc), nullptr, &rng2).result == CommandResult::Done && snap(resumed, rng0) == snap(w, rng0));
    const WorldSave q = load_world(save_career(w));
    CHECK(snap(q.world, rng0) == snap(w, rng0) && q.world.deals.queued_b == w.deals.queued_b);
    World w2 = q.world;
    run_due_user_deals(w, t, make_date(2023, 12, 31), nullptr, nullptr);
    CHECK(w.deals.queued_b.size() == 1 && on_loan(w.players[kTarget]));
    for (World* x : {&w, &w2}) run_due_user_deals(*x, t, make_date(2024, 1, 1), nullptr, nullptr);
    CHECK(w.deals.queued_b.empty() && !on_loan(w.players[kTarget]) && w.players[kTarget].wage == kHeldWage);
    CHECK(snap(w2, rng0) == snap(w, rng0));
    const WorldSave e = load_world(save_career(w));
    CHECK(snap(e.world, rng0) == snap(w, rng0));
  }
  {  // A4 refused: the player flagged to retire (Offer_Check -> 2): the flag, the new contract (status 2) and the slot only
    Loan l;
    World w = loan_in_force(l);
    w.date = make_date(2024, 1, 31);
    w.players[kTarget].w13c |= 1u << 26;
    Xorshift128 rng = rng0;
    const auto finance0 = w.finance.transfer;
    DealsReport r;
    const CommandReport rep = run_user_command(w, t, exercise(l.tc), &r, &rng);
    CHECK(rep.result == CommandResult::Done && !rep.executed && rep.contracts.size() == 1 && same_rng(rng, rng0));
    CHECK(r.answers.size() == 1 && r.answers[0].outcome == 2);
    if (rep.contracts.size() == 1) CHECK(C(w, rep.contracts[0])->status == 2);
    CHECK(C(w, l.tc)->buyout->byte_10 == 1 && C(w, l.pc)->status == 4 && is_invalid_date(C(w, l.pc)->status_date));
    CHECK(w.finance.transfer == finance0 && on_loan(w.players[kTarget]) && w.deals.queued_b.empty());
  }
  {  // L5: expiry without an exercise: the held PlayerContract ends (status 7) and the station unregisters it; the player goes back
    Loan l;
    World w = loan_in_force(l);
    w.date = kLoanEnd;
    CHECK(return_due_loans(w, t.development.rating) == 1);
    CHECK(C(w, l.pc) && C(w, l.pc)->status == 7 && in_roster(w, 1, kTarget) && !in_roster(w, 0, kTarget));
    station_daily_step(w.deals, w.date);
    CHECK(!C(w, l.pc) && C(w, l.tc));  // the loan TeamContract's own end is not read: it stays
  }
  {  // L5: an exercised buy-out whose player is still marked on loan at the end (queued, not yet due) keeps its held contract
    Loan l;
    World w = loan_in_force(l);
    for (Contract& c : w.deals.station.contracts) if (c.id == l.tc) c.buyout->byte_10 = 1;
    w.date = kLoanEnd;
    return_due_loans(w, t.development.rating);
    CHECK(C(w, l.pc) && C(w, l.pc)->status == 4);
  }
  std::printf(fails ? "user_loan_unit_test: FAILED (%d)\n" : "user_loan_unit_test: ok\n", fails);
  return fails ? 1 : 0;
}
