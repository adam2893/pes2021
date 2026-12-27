// A7 path I, stage I4 (docs/a7-path-i4-criteria-2026-12-13.md section 2): the user's counter-offer on an incoming offer (list 1; the user
// club is the seller). Internal tests on synthetic Worlds, no game data; they pin the port's static reading (probable), not the game.
//   I4-1 draft / submit on a list-1 slot        I4-2 gating (refusals leave the World byte for byte)
//   I4-3 chance terms, hand-computed            I4-4 draws (counting generator)
//   I4-5 refusal and lapse / release            I4-6 counter (A7 I4b: built, no longer a boundary)
//   I4-7 agreement, and the sale after a counter (S1c, session 146)    I4-8 repeated rounds, the rounds limit
//   I4-9 save / resume
//   I3b-1..6 (docs/a7-path-i3b-criteria-2026-12-20.md): round dates, the PlayerContract answered at the flush, its counter / refusal
//   failing closed, the accept executed through ProcessDeal -> PostDeal_B, save / resume.
// A7 I4b (docs/a7-path-i4b-criteria-2026-12-14.md) corrects I4: the user's list-1 re-offer is a round of kind 2 (SubmitReOffer v14 = 2 before the
// list switch, decompile line 191; PS4 0x1277620 v26 = 2), so it parks in agent list 3 (stage kind + 2), the CPU's answer rounds are kind 1, and
// the answer kind is k = 1 (rounds >> 1 limit, counter factors 0.85..0.95 / 0.7..0.8 / 0.6..0.7). Every expectation changed from I4 says so.
// Fixture values (hand-computed): the target's stored value 1,000,000 (Finance_Player_Value returns it while the stored age is 0); the
// seller's plan flags for him 0x04 (checked below: g + 0.2f), both ranking bytes 0, contract end 4 years out (Date_DaysBetween is the
// absolute difference, so the "< 365 days" -0.2f does not apply): Transfer_OfferFee g = 0 + 1 + 0.2f = 1.2f, the reference fee
// int(1.2f x 1,000,000.0f) = 1,200,000 (a loan x 0.3f: 360,000).
// t2 = trunc((fee / ref - 1) x -1 x 100).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "ml/accept_chance.h"
#include "ml/calendar.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_incoming.h"
#include "ml/user_offer.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
// The flush's generator for the incoming PlayerContract's answer (A7 I3b); its state is not checked by the tests that pass it.
static pes::competition::Xorshift128 g_post{{1u, 2u, 3u, 4u}};
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kBuyer = (9u << 14) | 1;
static const uint32_t kTarget = 4;
static const int kType = 7;  // the pending record's type (row set per test)

static World make_world(uint32_t today) {
  World w;
  for (auto [h, user] : {std::pair{kUser, true}, std::pair{kBuyer, false}}) {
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
    p.team0 = user ? kUser : kBuyer;
    p.stored_value = 1000000;
    w.teams[user ? 0 : 1].roster.push_back(i);
    w.dev[i].f[0] = 5;
    if (user) w.squad_meter.insert(i, 50);
  }
  w.manager_club = kUser;
  w.finance.loaded = true;
  w.finance.transfer = 1000000;
  w.finance.wage = 100000;
  w.season_month = 7;
  w.year = 2023;
  w.date = today;
  w.day = day_of_year(today);
  w.calendar.assign(365, CalendarRow{});
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2023, 1, 1));
  calendar_add(w, 8, make_date(2023, 1, 31));
  return w;
}

static MlTables make_tables() {
  MlTables t;
  t.development.boost.cls.assign(23, 0);
  t.development.boost.traits.assign(23, {16, 16, 16, 16, 16});
  return t;
}

static pes::scout::PassDeal deal(int32_t fee) {
  pes::scout::PassDeal d;
  d.player = kTarget;
  d.buyer = kBuyer;
  d.seller = kUser;
  d.transfer = true;
  d.fee = fee;
  d.contract_end = make_date(2027, 6, 30);
  d.wage = 42000;
  d.offer_value = 510000;
  return d;
}
static pes::scout::PassDeal loan(int32_t fee, uint32_t end) {
  pes::scout::PassDeal d = deal(fee);
  d.loan = true;
  d.loan_end = end;
  return d;
}

// The flush's post (A7 I3b) for the tests about the TeamContract: this fixture holds no asking price for the player (no tracker entry),
// so the incoming PlayerContract's answer fails closed before any draw (first_unsupported on the PC, its issue). That boundary and issue
// are cleared here; the PlayerContract stays status 1 with one round as before I3b. The I3b tests call post_incoming_offer directly.
static IncomingReport post_fixture(World& w, const MlTables& t, const pes::scout::PassDeal& d, uint32_t today, DealsReport* r) {
  const bool was_set = w.deals.first_unsupported.set();
  IncomingReport in = post_incoming_offer(w, t, d, today, &g_post, r);
  if (!was_set && in.player != kNoContract && w.deals.first_unsupported.contract == in.player) {
    w.deals.first_unsupported = UnsupportedBoundary{};
    std::erase_if(in.issues, [](const std::string& s) { return s.find("asking price") != std::string::npos; });
  }
  return in;
}

static const Contract* C(const World& w, uint16_t id) { return find_contract(w.deals.station, id); }
static Contract* M(World& w, uint16_t id) {
  for (Contract& c : w.deals.station.contracts) if (c.id == id) return &c;
  return nullptr;
}
static std::vector<std::pair<std::string, std::string>> snap(const World& w, const Xorshift128& r) { return world_state::snapshot(w, r); }
static void day(World& w, uint32_t d) {
  w.date = d;
  w.day = day_of_year(d);
  tracker_daily_step(w.deals, d, false, nullptr);
  station_daily_step(w.deals, d, nullptr, nullptr, nullptr);
}
static bool has_issue(const std::vector<std::string>& v, const char* s) {
  return std::any_of(v.begin(), v.end(), [&](const std::string& x) { return x.find(s) != std::string::npos; });
}
static const Negotiation& neg(const World& w, size_t list = 1, size_t slot = 0) { return w.deals.lists[list][slot].negotiations[0]; }

// A generator whose next draws are Below(10000) (when lim10k > 0: < lim10k if lt, else >=) and then Below(100) == v.
static Xorshift128 rng_giving(int v, uint32_t lim10k = 0, bool lt = true) {
  for (uint32_t s = 1;; ++s) {
    Xorshift128 r;
    r.s = {123456789u, 362436069u, 521288629u, s};
    Xorshift128 c = r;
    if (lim10k && (c.below(10000) < lim10k) != lt) continue;
    if (int(c.below(100)) == v) return r;
  }
}

// A generator whose next draws are Below(100) == 99 (a miss at chance 75) and then Below(10) == r (the k = 1 counter's draw).
static Xorshift128 rng_counter(int r, int first = 99) {
  for (uint32_t s = 1;; ++s) {
    Xorshift128 g;
    g.s = {123456789u, 362436069u, 521288629u, s};
    Xorshift128 c = g;
    if (int(c.below(100)) == first && int(c.below(10)) == r) return g;
  }
}

static std::optional<int> chance(const World& w, const MlTables& t, const Contract& c, Xorshift128* rng, std::vector<std::string>* issues = nullptr) {
  std::vector<std::string> local;
  std::vector<std::string>& is = issues ? *issues : local;
  pes::scout::DayCalendar cal(w, false, is);
  return club_accept_chance(ChanceContext{w, t, cal, w.date, is, rng}, c);
}

// The target's tracker entry (the fee cap source: entry offer value) and a pending record for him.
static void add_entry(World& w, int32_t offer_value) {
  Contract pc;
  pc.kind = kContractPlayer;
  pc.subject = kTarget;
  pc.buyer = kUser;
  pc.offer_value = offer_value;
  const uint16_t id = register_contract(w.deals.station, pc, 5);
  w.deals.entries.push_back(reference(*find_contract(w.deals.station, id)));
  w.deals.entries_known = true;
}
static void add_pending(World& w, int32_t value, uint32_t club0 = 0xFFFFFFFFu) {
  PendingEvent e;
  e.player = kTarget;
  e.type = kType;
  e.value = value;
  e.clubs[0] = club0;
  w.player_events.pending.push_back(e);
}

constexpr int kRefuseFee = 2500000;  // t2 = trunc((2.5 - 1) x -1 x 100) = -150: the chance clamps to 0 (a refusal, one draw)
constexpr int kFee75 = 1500000;      // t2 = -25: chance 75 (hit: agreed; miss: counter)

// The re-offer with the tracker's entries known, as in a career of the port: the offer screen caps the user's fee at the release fee for a seller
// too (0x140BA1550 sets it for every list). The rest of a case keeps its own entries (one of them has none on purpose).
static OfferReport user_reoffer(World& w, const MlTables& t, const ReOffer& ro, DealsReport* r, Xorshift128* rng) {
  const bool known = std::exchange(w.deals.entries_known, true);
  const OfferReport rep = run_user_reoffer(w, t, ro, r, rng);
  w.deals.entries_known = known;
  return rep;
}

// One re-offer on the slot, then the answer on its due day (3 days on): returns the report. The answered fee is `fee` also where the user's own
// screen would have capped it.
struct Run {
  OfferReport rep;
  DealsReport dr;
  std::vector<std::string> issues;
  std::vector<uint32_t> trace;
};
static Run reoffer_and_answer(World& w, const MlTables& t, Xorshift128 rng, int32_t fee) {
  Run r;
  ReOffer ro;
  ro.list = 1;
  ro.fee = fee;
  r.rep = user_reoffer(w, t, ro, &r.dr, nullptr);
  for (uint16_t id : r.rep.contracts) M(w, id)->fee = M(w, id)->fee_first = fee;
  rng.trace = &r.trace;
  const uint32_t due = r.rep.deadline;
  w.date = due;
  w.day = day_of_year(due);
  send_due_negotiations(w, t, due, rng, &r.dr, &r.issues);
  rng.trace = nullptr;
  return r;
}

int main() {
  const Xorshift128 rng0{{0x12345678u, 0x9abcdef0u, 0x0fedcba9u, 0x87654321u}};
  const uint32_t jul4 = make_date(2023, 7, 4), jul7 = make_date(2023, 7, 7), aug31 = make_date(2023, 8, 31);
  MlTables t = make_tables();

  {  // precondition of every hand-computed value: the seller's plan flags for the target are 0x04
    World w = make_world(jul4);
    CHECK(pes::scout::plan_flags_of(w, t, pes::scout::build_club_plan(w, t, 0), kTarget) == 0x04);
  }

  {  // I4-1 draft and submit
    World w = make_world(jul4);
    DealsReport r;
    const IncomingReport in = post_fixture(w, t, deal(675400), jul4, &r);
    CHECK(in.posted);
    const size_t msgs0 = r.station_messages.size();
    Xorshift128 rng = rng0;
    std::vector<uint32_t> trace;
    rng.trace = &trace;
    ReOffer ro;
    ro.list = 1;
    ro.slot = 0;
    ro.fee = 900000;
    const OfferReport rep = user_reoffer(w, t, ro, &r, &rng);
    CHECK(rep.result == OfferReport::Result::Done && rep.list == 1 && rep.contracts.size() == 1 && rep.deadline == jul7);
    CHECK(trace.empty() && rng.s == rng0.s);  // no draw
    const Contract* cp = C(w, rep.contracts.at(0));
    CHECK(cp && cp->id != in.team && cp->kind == kContractTeam && cp->status == 1 && cp->fee == 900000 && cp->fee_first == 900000 &&
          cp->buyer == kBuyer && cp->subject == kUser && cp->player == kTarget);
    CHECK(cp && !cp->resell);  // the default ResellOption (byte +0xC 0) is pruned by the submit as on list 0
    CHECK(C(w, in.team)->status == 1 && C(w, in.team)->fee == 675400);  // the CPU's offer is untouched
    const auto& rounds = neg(w).rounds;
    CHECK(w.deals.lists[1].size() == 1 && rounds.size() == 2 && rounds[0].contract == in.team && rounds[0].kind == 1 &&
          rounds[1].contract == rep.contracts[0] && rounds[1].kind == 2 && rounds[1].date_a == jul4 && rounds[1].date_b == jul7);
    CHECK(r.station_messages.size() == msgs0 + 1 && r.station_messages.back() == std::make_pair(uint32_t(kMsgOfferRound), uint64_t(rep.contracts[0])));
    // I4b 1.1 / 1.2: the kind-2 round parks in agent list kind + 2 = 3 (ComAgent_RunDealStep), not list 1
    CHECK(w.deals.agent_lists[3].size() == 1 && w.deals.agent_lists[3][0].rounds.back().contract == rep.contracts[0]);
    CHECK(w.deals.agent_lists[kContractTeam].empty() && w.deals.agent_lists[2].empty() && w.deals.agent_lists[0].empty());
    // The user's fee is capped at the release fee (the entry's offer value) as a buyer's is; without known entries nothing is submitted.
    World k = make_world(jul4);
    add_entry(k, 800000);
    post_fixture(k, t, deal(675400), jul4, nullptr);
    const OfferReport capped = user_reoffer(k, t, ro, nullptr, nullptr);
    CHECK(capped.result == OfferReport::Result::Done && C(k, capped.contracts.at(0))->fee == 800000 && C(k, capped.contracts.at(0))->fee_first == 900000);
    World no = make_world(jul4);
    post_fixture(no, t, deal(675400), jul4, nullptr);
    CHECK(run_user_reoffer(no, t, ro, nullptr, nullptr).result == OfferReport::Result::Unsupported && neg(no).rounds.size() == 1);
    // a ResellOption already on the incoming TeamContract is kept (copied with a non-zero byte)
    World v = make_world(jul4);
    const IncomingReport in2 = post_fixture(v, t, deal(675400), jul4, nullptr);
    M(v, in2.team)->resell = Contract::Resell{0, 50, 0xFFFFFFFFu, 0xFFFFFFFFu};
    const OfferReport rep2 = user_reoffer(v, t, ro, nullptr, nullptr);
    CHECK(rep2.result == OfferReport::Result::Done && C(v, rep2.contracts.at(0))->resell && C(v, rep2.contracts[0])->resell->byte_c == 50);
  }

  {  // I4-2 gating
    World w = make_world(jul4);
    const IncomingReport in = post_fixture(w, t, deal(675400), jul4, nullptr);
    ReOffer ro;
    ro.list = 1;
    ro.fee = 900000;
    auto refused = [&](World& x, const ReOffer& cmd, OfferReport::Result want) {
      const auto s0 = snap(x, rng0);
      const OfferReport rep = user_reoffer(x, t, cmd, nullptr, nullptr);
      return rep.result == want && !rep.issues.empty() && snap(x, rng0) == s0;
    };
    ReOffer bad = ro;
    bad.slot = 3;
    CHECK(refused(w, bad, OfferReport::Result::Invalid));  // no such slot
    bad = ro;
    bad.list = 2;
    CHECK(refused(w, bad, OfferReport::Result::Invalid));
    bad.list = -1;
    CHECK(refused(w, bad, OfferReport::Result::Invalid));
    World x = make_world(jul4);  // the seller is not the user club
    const IncomingReport in3 = post_fixture(x, t, deal(675400), jul4, nullptr);
    M(x, in3.team)->subject = kBuyer;
    CHECK(refused(x, ro, OfferReport::Result::Unsupported));
    World y = make_world(jul4);  // exchange players
    const IncomingReport in4 = post_fixture(y, t, deal(675400), jul4, nullptr);
    M(y, in4.team)->members = {uint64_t(7)};
    CHECK(refused(y, ro, OfferReport::Result::Unsupported));
    // accepted once; a kind-2 round waiting for the CPU then refuses a second one; after the CPU's answer (kind 1) it is open again (I4b 1.5)
    CHECK(user_reoffer(w, t, ro, nullptr, nullptr).result == OfferReport::Result::Done);
    CHECK(refused(w, ro, OfferReport::Result::Unsupported));
    CHECK(neg(w).rounds.size() == 2 && C(w, in.team));
    World z = make_world(jul4);
    post_fixture(z, t, deal(675400), jul4, nullptr);
    ro.fee = kRefuseFee;
    const Run run = reoffer_and_answer(z, t, rng_giving(0), kRefuseFee);
    CHECK(run.rep.result == OfferReport::Result::Done && neg(z).rounds.size() == 3 && neg(z).rounds.back().kind == 1);  // I4b 1.3: the CPU's refusal is kind 1
    ro.fee = 800000;
    CHECK(user_reoffer(z, t, ro, nullptr, nullptr).result == OfferReport::Result::Done && neg(z).rounds.size() == 4);
  }

  {  // I4-3 the chance terms
    World w = make_world(jul4);
    const IncomingReport in = post_fixture(w, t, deal(kFee75), jul4, nullptr);
    const Contract& tc = *C(w, in.team);
    CHECK(chance(w, t, tc, nullptr) == 75);  // t1 100, t2 trunc((1,500,000 / 1,200,000 - 1) x -1 x 100) = -25, no terms
    // resell sign -1 (value 50 at byte +0xC): trunc(100 x -1 / 10) = -10, then trunc(50 x -1 / 500 x 100 + -10) = -20 -> 55
    M(w, in.team)->resell = Contract::Resell{0, 50, 0xFFFFFFFFu, 0xFFFFFFFFu};
    CHECK(chance(w, t, *C(w, in.team), nullptr) == 55);
    M(w, in.team)->resell.reset();
    // clamp both ways: 2,500,000 -> t2 -150 -> 0; 500,000 -> t2 +58 -> 158 -> 100
    M(w, in.team)->fee = kRefuseFee;
    CHECK(chance(w, t, *C(w, in.team), nullptr) == 0);
    M(w, in.team)->fee = 500000;
    CHECK(chance(w, t, *C(w, in.team), nullptr) == 100);
    // exchange players fail closed (issue, nullopt)
    M(w, in.team)->fee = kFee75;
    M(w, in.team)->members = {uint64_t(7)};
    std::vector<std::string> iss;
    CHECK(!chance(w, t, *C(w, in.team), nullptr, &iss) && has_issue(iss, "exchange"));
    // buyer = user club and seller = user club is neither branch
    M(w, in.team)->members.clear();
    M(w, in.team)->buyer = kUser;
    CHECK(!chance(w, t, *C(w, in.team), nullptr));
  }
  {  // I4-3 no fee-cap short-circuit: a tracker entry whose offer value (500,000) is below the fee (1,500,000) does not give 10000 as on the buyer side
    World w = make_world(jul4);
    add_entry(w, 500000);
    const IncomingReport in = post_fixture(w, t, deal(kFee75), jul4, nullptr);
    CHECK(chance(w, t, *C(w, in.team), nullptr) == 75);
  }
  {  // I4-3 loans: reference 360,000 (x 0.3f), fee 450,000 -> t2 -25. Loan term: the buyer team +0x63C bits 25..26 == 1 and a loan date
    const uint32_t far = make_date(2024, 6, 30), near = make_date(2023, 11, 30);  // 355 and 143 days from 4 July (365-day years)
    for (const auto& [end, w63c, want] : {std::tuple{far, 1u << 25, 85}, std::tuple{near, 1u << 25, 65}, std::tuple{far, 0u, 75},
                                          std::tuple{near, 2u << 25, 75}, std::tuple{near, 3u << 25, 75}}) {
      World w = make_world(jul4);
      w.teams[1].search.w63c = w63c;
      const IncomingReport in = post_fixture(w, t, loan(450000, end), jul4, nullptr);
      CHECK(in.posted && chance(w, t, *C(w, in.team), nullptr) == want);
    }
  }
  {  // I4-3 / I4-4 the pending record: the valuation replaces Transfer_OfferFee
    // no gate (row gate 0): ref = 1,000,000 x factor 1, cap 0 (entry offer value 0); fee 1,500,000 -> t2 -50 -> 50; no draw
    {
      World w = make_world(jul4);
      MlTables tp = make_tables();
      add_entry(w, 0);
      add_pending(w, 123456);
      const IncomingReport in = post_fixture(w, t, deal(1500000), jul4, nullptr);
      Xorshift128 rng = rng0;
      std::vector<uint32_t> trace;
      rng.trace = &trace;
      std::vector<std::string> iss;
      CHECK(chance(w, tp, *C(w, in.team), &rng, &iss) == 50 && trace.empty());
      std::vector<std::string> iss2;  // no generator: the valuation may draw, so nullopt
      CHECK(!chance(w, tp, *C(w, in.team), nullptr, &iss2) && has_issue(iss2, "valuation"));
      tp.transfers.pe.rows[kType].value_factor = 0.5f;  // ref 500,000: fee 1,500,000 -> t2 trunc((3 - 1) x -100) = -200 -> 0
      CHECK(chance(w, tp, *C(w, in.team), &rng, &iss) == 0);
    }
    // gate holds (row gate 0.1, club0 the buyer ranked 9, setting 3, cap 5000 <= the fee): one Below(10000) against 1000 first
    auto gated = [&](int32_t fee, bool hit, int want_chance, int32_t rec_value) {
      World w = make_world(jul4);
      MlTables tp = make_tables();
      tp.transfers.pe.rows[kType].gate = 0.1f;
      w.club_rank_byte[kBuyer] = 9;
      w.renewal_setting = 3;
      add_entry(w, 5000);
      add_pending(w, rec_value, kBuyer);
      const IncomingReport in = post_fixture(w, t, deal(fee), jul4, nullptr);
      Xorshift128 rng = rng_giving(0, 1000, hit);
      std::vector<uint32_t> trace;
      rng.trace = &trace;
      const std::optional<int> c = chance(w, tp, *C(w, in.team), &rng);
      return c == want_chance && trace == std::vector<uint32_t>{10000};
    };
    CHECK(gated(3750, true, 75, 3000));   // hit: min(record value 3000, cap 5000) = 3000; 3750 / 3000 = 1.25 -> -25
    CHECK(gated(5625, false, 75, 3000));  // miss: the value is above the cap: trunc(5000 x 0.9f) = 4500; 5625 / 4500 = 1.25 -> -25
  }

  {  // I4-4 draws through the answer: one Below(100); with the valuation's gate also one Below(10000) before it
    World w = make_world(jul4);
    post_fixture(w, t, deal(675400), jul4, nullptr);
    const Run r = reoffer_and_answer(w, t, rng_giving(99), kFee75);
    CHECK(r.trace == std::vector<uint32_t>{100});
    CHECK(r.dr.answers.size() == 1 && r.dr.answers[0].chance == 75 && r.dr.answers[0].drew && r.dr.answers[0].outcome == 1);
    World g = make_world(jul4);
    MlTables tp = make_tables();
    tp.transfers.pe.rows[kType].gate = 0.1f;
    g.club_rank_byte[kBuyer] = 9;
    g.renewal_setting = 3;
    add_entry(g, 5000);
    add_pending(g, 3000, kBuyer);
    post_fixture(g, t, deal(675400), jul4, nullptr);
    const Run q = reoffer_and_answer(g, tp, rng_giving(0, 1000, true), 3750);  // hit: ref 3000, t2 -25, chance 75; then Below(100) = 0 < 75
    CHECK((q.trace == std::vector<uint32_t>{10000, 100}));
    CHECK(q.dr.answers.size() == 1 && q.dr.answers[0].chance == 75 && q.dr.answers[0].outcome == 3 && q.dr.answers[0].drew);
  }

  {  // I4-5 refusal (chance 0, one draw), then the slot lapses and everything is released
    World w = make_world(jul4);
    const IncomingReport in = post_fixture(w, t, deal(675400), jul4, nullptr);
    const Run r = reoffer_and_answer(w, t, rng_giving(50), kRefuseFee);
    const uint16_t copy = r.rep.contracts.at(0);
    CHECK(r.trace == std::vector<uint32_t>{100});
    CHECK(r.dr.answers.size() == 1 && r.dr.answers[0].outcome == 2 && r.dr.answers[0].chance == 0);
    CHECK(C(w, copy)->status == 2);
    const auto& rounds = neg(w).rounds;
    CHECK(rounds.size() == 3 && rounds[2].contract == copy && rounds[2].kind == 1 && rounds[2].date_a == jul7 && rounds[2].date_b == aug31);  // I4b 1.3: kind 1
    CHECK(!w.deals.first_unsupported.set() && r.issues.empty());
    CHECK(w.players[kTarget].team0 == kUser);
    CHECK(w.deals.lists[1].size() == 1);  // the slot stays until the tracker closes it
    for (uint32_t d = make_date(2023, 7, 8); !date_before(make_date(2023, 9, 5), d); d = date_from_day_number(day_number(d) + 1)) day(w, d);
    CHECK(w.deals.lists[1].empty() && w.deals.agent_posted.empty());
    CHECK(!C(w, in.team) && !C(w, copy) && w.deals.station.contracts.empty());  // incl. the PlayerContract (I3 release): no orphan
    for (const auto& l : w.deals.agent_lists) CHECK(l.empty());
  }

  {  // I4-6 / I4b-4 counter (chance 75, a miss): built by the shared counter builder, k = 1 (reading 1.4), registered status 1, round kind 1
    // Draws: Below(100) = 99, then Below(n), n = cvtt(0.95f x 100) - cvtt(0.85f x 100) = 95 - 85 = 10: fee = cvtt(1,500,000 x ((r + 85) / 100)).
    auto expect_fee = [](int r) { return int32_t(1500000.0f * (float(r + 85) / 100.0f)); };
    for (int r : {0, 5, 9}) {
      World w = make_world(jul4);
      add_entry(w, 0);  // the fee cap source (UserOffer_FeeCap = the tracker entry's offer value); 0: no cap
      const IncomingReport in = post_fixture(w, t, deal(675400), jul4, nullptr);
      const size_t n0 = w.deals.station.contracts.size();
      const Run run = reoffer_and_answer(w, t, rng_counter(r), kFee75);
      const uint16_t copy = run.rep.contracts.at(0);
      CHECK(run.dr.answers.size() == 1 && run.dr.answers[0].outcome == 1 && run.dr.answers[0].chance == 75);
      CHECK((run.trace == std::vector<uint32_t>{100, 10}));
      const auto& rounds = neg(w).rounds;
      CHECK(rounds.size() == 3 && rounds[2].kind == 1 && rounds[2].date_a == jul7 && rounds[2].date_b == aug31 && rounds[2].contract != copy);
      const Contract* cc = rounds.size() == 3 ? C(w, rounds[2].contract) : nullptr;
      CHECK(cc && cc->status == 1 && cc->kind == kContractTeam && cc->buyer == kBuyer && cc->subject == kUser && cc->fee == expect_fee(r) &&
            cc->fee_first == expect_fee(r));
      CHECK(cc && cc->fee >= 1275000 && cc->fee <= 1425000);  // 85 % .. 94 % of the user's 1,500,000
      CHECK(C(w, copy)->status == 1 && C(w, in.team)->status == 1 && w.deals.station.contracts.size() == n0 + 2);  // the copy and the counter
      CHECK(!w.deals.first_unsupported.set() && run.issues.empty());
      CHECK(w.players[kTarget].team0 == kUser && w.finance.transfer == 1000000 && w.deals.queued.empty());
      for (const auto& l : w.deals.agent_lists) CHECK(l.empty());
      // the slot reopens: the user can re-offer (last round kind 1)
      ReOffer ro;
      ro.list = 1;
      ro.fee = kFee75;
      CHECK(user_reoffer(w, t, ro, nullptr, nullptr).result == OfferReport::Result::Done && neg(w).rounds.size() == 4 && neg(w).rounds.back().kind == 2);
    }
    // the fee cap: the entry's offer value 1,000,000 is below every counter (>= 1,275,000): the counter is the cap
    {
      World w = make_world(jul4);
      add_entry(w, 1000000);
      post_fixture(w, t, deal(675400), jul4, nullptr);
      const Run run = reoffer_and_answer(w, t, rng_counter(9), kFee75);
      CHECK(run.dr.answers.size() == 1 && run.dr.answers[0].outcome == 1 && neg(w).rounds.size() == 3);
      CHECK(neg(w).rounds.size() == 3 && C(w, neg(w).rounds[2].contract)->fee == 1000000 && C(w, neg(w).rounds[2].contract)->fee_first == 1000000);
    }
    // previous-round rule (k = 1): a second counter below the first counter's first fee takes the first counter's terms; above it, its own
    for (auto [r1, r2] : {std::pair{9, 0}, std::pair{0, 9}}) {
      World w = make_world(jul4);
      add_entry(w, 0);
      post_fixture(w, t, deal(675400), jul4, nullptr);
      reoffer_and_answer(w, t, rng_counter(r1), kFee75);
      const int32_t f1 = expect_fee(r1), f2 = expect_fee(r2);
      CHECK(neg(w).rounds.size() == 3 && C(w, neg(w).rounds[2].contract)->fee == f1);
      const Run run2 = reoffer_and_answer(w, t, rng_counter(r2), kFee75);  // rounds 4 at the answer: many = true, the k = 1 factors do not use it
      CHECK(run2.dr.answers.size() == 1 && run2.dr.answers[0].outcome == 1 && neg(w).rounds.size() == 5 && neg(w).rounds.back().kind == 1);
      const Contract* c2 = C(w, neg(w).rounds.back().contract);
      CHECK(c2 && c2->fee_first == std::max(f1, f2) && c2->fee == std::max(f1, f2) && c2->status == 1);
      CHECK(!w.deals.first_unsupported.set() && run2.issues.empty());
    }
    // the other chance bands of counter_factors (k = 1): >= 50 (0.85, 0.95); 30..49 (0.7, 0.8); < 30 (0.6, 0.7)
    for (auto [c, lo, hi] : {std::tuple{50, 0.85f, 0.95f}, std::tuple{100, 0.85f, 0.95f}, std::tuple{49, 0.7f, 0.8f}, std::tuple{30, 0.7f, 0.8f},
                             std::tuple{29, 0.6f, 0.7f}, std::tuple{0, 0.6f, 0.7f}}) {
      const auto f = counter_factors(true, 1, c, false, false);
      CHECK(f && f->lo == lo && f->hi == hi);
      const auto g = counter_factors(true, 1, c, true, true);  // hit / many do not change the k = 1 table
      CHECK(g && g->lo == lo && g->hi == hi);
    }
    // a lower band through the whole flow: fee 1,920,000 (chance 40, a hit counters) and 2,160,000 (chance 20)
    for (auto [fee, ch, lo100] : {std::tuple{1920000, 40, 70}, std::tuple{2160000, 20, 60}}) {
      World w = make_world(jul4);
      add_entry(w, 0);
      post_fixture(w, t, deal(675400), jul4, nullptr);
      Xorshift128 g = rng_giving(0);
      const Run run = reoffer_and_answer(w, t, g, fee);
      CHECK(run.dr.answers.size() == 1 && run.dr.answers[0].outcome == 1 && std::abs(run.dr.answers[0].chance - ch) <= 1);
      CHECK((run.trace == std::vector<uint32_t>{100, 10}));
      g.below(100);
      const int r = int(g.below(10));
      const Contract* cc = neg(w).rounds.size() == 3 ? C(w, neg(w).rounds[2].contract) : nullptr;
      CHECK(cc && cc->fee == int32_t(float(fee) * (float(r + lo100) / 100.0f)));
      CHECK(cc && cc->fee >= fee * lo100 / 100 && cc->fee < fee * (lo100 + 10) / 100);
    }
    // fail closed without the tracker entries (UserOffer_FeeCap not decidable): no counter drawn or posted, the boundary set once, RNG not the game's
    {
      World w = make_world(jul4);
      post_fixture(w, t, deal(675400), jul4, nullptr);
      const size_t n0 = w.deals.station.contracts.size();
      const Run run = reoffer_and_answer(w, t, rng_counter(3), kFee75);
      const uint16_t copy = run.rep.contracts.at(0);
      CHECK(run.dr.answers.size() == 1 && run.dr.answers[0].outcome == 1 && run.trace == std::vector<uint32_t>{100});
      CHECK(w.deals.first_unsupported.set() && w.deals.first_unsupported.contract == copy && w.deals.first_unsupported.date == jul7);
      CHECK(run.issues.size() == 1 && has_issue(run.issues, "fee cap"));
      CHECK(w.deals.station.contracts.size() == n0 + 1 && neg(w).rounds.size() == 2 && C(w, copy)->status == 1);
      CHECK(w.players[kTarget].team0 == kUser && w.deals.agent_posted.size() == 2 && w.deals.queued.empty());
      // once: a boundary already set is kept
      World v = make_world(jul4);
      post_fixture(v, t, deal(675400), jul4, nullptr);
      v.deals.first_unsupported = {make_date(2023, 6, 1), 0x777};
      reoffer_and_answer(v, t, rng_counter(3), kFee75);
      CHECK(v.deals.first_unsupported.contract == 0x777 && v.deals.first_unsupported.date == make_date(2023, 6, 1));
    }
    // RunDealStep (I4b 1.2) ports only status 1 for a kind-2 round: any other status is not parked or sent (status 2 -> OnCounterOffer, 3 / 4
    // -> ProcessDeal are not ported); nothing happens
    for (int st : {2, 3, 4}) {
      World w = make_world(jul4);
      post_fixture(w, t, deal(675400), jul4, nullptr);
      ReOffer ro;
      ro.list = 1;
      ro.fee = kFee75;
      user_reoffer(w, t, ro, nullptr, nullptr);
      w.deals.agent_lists[3].clear();
      M(w, neg(w).rounds.back().contract)->status = uint8_t(st);
      Xorshift128 g = rng0;
      deliver_negotiation(w, t, neg(w), jul4, &g, nullptr, nullptr, nullptr);
      CHECK(g.s == rng0.s);
      for (const auto& l : w.deals.agent_lists) CHECK(l.empty());
    }
  }

  {  // I4-7 agreement (chance 75, a hit): status 3, the kind-1 round to the user; nothing moves before the user accepts it
    World w = make_world(jul4);
    const IncomingReport in = post_fixture(w, t, deal(675400), jul4, nullptr);
    const Run r = reoffer_and_answer(w, t, rng_giving(0), kFee75);
    const uint16_t copy = r.rep.contracts.at(0);
    CHECK(r.dr.answers.size() == 1 && r.dr.answers[0].outcome == 3 && r.trace == std::vector<uint32_t>{100});
    CHECK(C(w, copy)->status == 3);
    const auto& rounds = neg(w).rounds;
    CHECK(rounds.size() == 3 && rounds[2].contract == copy && rounds[2].kind == 1 && rounds[2].date_a == jul7 && rounds[2].date_b == aug31);  // I4b 1.3: kind 1
    CHECK(!w.deals.first_unsupported.set() && r.issues.empty());
    CHECK(w.players[kTarget].team0 == kUser && std::count(w.teams[0].roster.begin(), w.teams[0].roster.end(), kTarget) == 1);
    CHECK(std::count(w.teams[1].roster.begin(), w.teams[1].roster.end(), kTarget) == 0);
    CHECK(C(w, in.team) && C(w, in.player) && C(w, copy) && w.deals.agent_posted.size() == 2);  // contracts stay registered and owned
    CHECK(w.finance.transfer == 1000000 && w.finance.ledger.empty() && w.deals.queued.empty());
    // ComAgent_RunDealStep stored the user's round on list 4 (agent_store): its last contract is the user's
    CHECK(w.deals.agent_posted[0].negotiation.rounds.size() == 2 && w.deals.agent_posted[0].negotiation.rounds.back().contract == copy);
  }

  // The sale after a counter: the user accepts the club's agreement (hit) or the club's own counter (miss). The accept books the fee of the
  // contract accepted, once, and the group (that contract and the player's) runs on the activation date.
  for (bool hit : {true, false}) {
    World w = make_world(jul4);
    add_entry(w, 0);
    Xorshift128 g = rng0;
    const IncomingReport in = post_incoming_offer(w, t, deal(675400), jul4, &g, nullptr);
    CHECK(in.posted && C(w, in.player)->status == 3);
    const Run r = reoffer_and_answer(w, t, hit ? rng_giving(0) : rng_counter(5), kFee75);
    const uint16_t last = neg(w).rounds.back().contract;
    CHECK(hit ? last == r.rep.contracts.at(0) && C(w, last)->status == 3 : last != r.rep.contracts.at(0) && C(w, last)->status == 1);
    const int32_t fee = C(w, last)->fee;
    CHECK(hit ? fee == kFee75 : fee < kFee75);
    const uint32_t jul8 = make_date(2023, 7, 8);
    UserCommand cmd;
    cmd.id = kCmdAcceptOffer;
    cmd.contract_a = last;
    cmd.contract_b = in.player;
    Xorshift128 a = rng0;
    const CommandReport c = run_user_command(w, t, cmd, nullptr, &a);
    CHECK(c.result == CommandResult::Done && c.activation == jul8 && !w.deals.first_unsupported.set());
    CHECK(w.finance.transfer == 1000000 + fee && w.finance.ledger.size() == 1);
    CHECK(w.deals.queued.size() == 1 && (w.deals.queued[0] == std::vector<uint16_t>{last, in.player}) && w.deals.agent_posted.empty());
    // The station unregisters the earlier rounds' contracts with the deal (ContractStation_PostDeal_C 0x140F54DF0): the offer, and the user's
    // own counter when the club answered it with another one.
    CHECK(C(w, last)->status == 4 && C(w, in.player)->status == 4 && !C(w, in.team) && (hit || !C(w, r.rep.contracts.at(0))));
    CHECK(w.deals.station.contracts.size() == 3);  // those two and the player's running contract (add_entry)
    World u = load_world(save_career(w)).world;
    for (World* x : {&w, &u}) {
      x->date = jul8;
      x->day = day_of_year(jul8);
      std::vector<std::string> iss;
      run_due_user_deals(*x, t, jul8, nullptr, &iss, nullptr);
      CHECK(x->players[kTarget].team0 == kBuyer && x->deals.queued.empty() && x->finance.transfer == 1000000 + fee);
      CHECK(std::count(x->teams[0].roster.begin(), x->teams[0].roster.end(), kTarget) == 0 && std::count(x->teams[1].roster.begin(), x->teams[1].roster.end(), kTarget) == 1);
    }
    CHECK(snap(u, rng0) == snap(w, rng0));
  }

  {  // I4-8 / I4b-6 repeated rounds: each refused answer reopens the slot; k = 1 (I4b 1.4): with 8 rounds (8 >> 1 = 4 > 3, the 4th answer) the answer is a refusal without a draw
    World w = make_world(jul4);
    post_fixture(w, t, deal(675400), jul4, nullptr);
    for (int i = 1; i <= 5; ++i) {
      const size_t rounds0 = neg(w).rounds.size();
      CHECK(rounds0 == size_t(2 * i - 1));
      const Run r = reoffer_and_answer(w, t, rng_giving(50), kRefuseFee);
      CHECK(r.rep.result == OfferReport::Result::Done && r.dr.answers.size() == 1 && r.dr.answers[0].outcome == 2);
      if (i <= 3) CHECK(r.trace == std::vector<uint32_t>{100} && r.dr.answers[0].drew && r.dr.answers[0].chance == 0);
      else CHECK(r.trace.empty() && !r.dr.answers[0].drew && r.dr.answers[0].chance == -1);  // the rounds limit: no chance, no draw
      CHECK(neg(w).rounds.size() == rounds0 + 2 && neg(w).rounds.back().kind == 1 && C(w, neg(w).rounds.back().contract)->status == 2);
      CHECK(!w.deals.first_unsupported.set());
      w.date = jul4;  // the next re-offer starts from the same day (deadline + 3)
      w.day = day_of_year(jul4);
    }
  }

  {  // I4-9 / I4b-7 save / resume at parked (list 3), countered, and re-offered; resume equals the uninterrupted run
    for (int hit : {0, 99}) {  // an agreement and a counter
      World w = make_world(jul4);
      add_entry(w, 0);
      post_fixture(w, t, deal(675400), jul4, nullptr);
      ReOffer ro;
      ro.list = 1;
      ro.fee = kFee75;
      user_reoffer(w, t, ro, nullptr, nullptr);
      World v = load_world(save_career(w)).world;  // parked in agent list 3
      CHECK(snap(v, rng0) == snap(w, rng0) && v.deals.agent_lists[3].size() == 1);
      Xorshift128 ra = hit ? rng_counter(4) : rng_giving(0), rb = ra;
      for (auto [x, rng] : {std::pair{&w, &ra}, std::pair{&v, &rb}}) {
        x->date = jul7;
        x->day = day_of_year(jul7);
        send_due_negotiations(*x, t, jul7, *rng, nullptr, nullptr);
      }
      CHECK(snap(v, ra) == snap(w, ra) && ra.s == rb.s && !w.deals.first_unsupported.set());
      World u = load_world(save_career(w)).world;  // after the answer (countered / agreed)
      CHECK(snap(u, ra) == snap(w, ra));
      CHECK(u.deals.first_unsupported.contract == w.deals.first_unsupported.contract && u.deals.first_unsupported.date == w.deals.first_unsupported.date);
      if (hit) {  // re-offered after the counter, saved parked, answered on the date: all three equal
        user_reoffer(w, t, ro, nullptr, nullptr);
        user_reoffer(u, t, ro, nullptr, nullptr);
        World q = load_world(save_career(w)).world;
        CHECK(snap(q, ra) == snap(w, ra) && q.deals.agent_lists[3].size() == 1 && neg(q).rounds.size() == 4);
        Xorshift128 r1 = rng_counter(1), r2 = r1, r3 = r1;
        const uint32_t jul10 = make_date(2023, 7, 10);
        for (auto [x, rng] : {std::tuple{&w, &r1}, std::tuple{&u, &r2}, std::tuple{&q, &r3}}) {
          x->date = jul10;
          x->day = day_of_year(jul10);
          send_due_negotiations(*x, t, jul10, *rng, nullptr, nullptr);
        }
        CHECK(snap(u, r1) == snap(w, r1) && snap(q, r1) == snap(w, r1) && r1.s == r2.s && r1.s == r3.s && neg(w).rounds.size() == 5);
      }
      for (World* x : {&w, &u}) for (uint32_t d = make_date(2023, 7, 11); !date_before(make_date(2023, 9, 5), d); d = date_from_day_number(day_number(d) + 1)) day(*x, d);
      CHECK(snap(u, ra) == snap(w, ra));
    }
  }

  // A7 I3b (docs/a7-path-i3b-criteria-2026-12-20.md): the incoming PlayerContract answered at the flush, the accept executed through the
  // agent's ProcessDeal -> PostDeal_B. The fixture holds the player's asking price (a tracker entry), so the PC's chance is computable
  // (100 here: the wage bonus dominates).
  {  // I3b-1 round_deadline: (round kind, contract kind, side)
    World w = make_world(jul4);
    Contract tc_user_sells;
    tc_user_sells.kind = kContractTeam;
    tc_user_sells.buyer = kBuyer;
    tc_user_sells.subject = kUser;
    Contract pc_cpu_buys;
    pc_cpu_buys.kind = kContractPlayer;
    pc_cpu_buys.buyer = kBuyer;
    pc_cpu_buys.subject = kTarget;
    Contract pc_user_buys = pc_cpu_buys;
    pc_user_buys.buyer = kUser;
    CHECK(round_deadline(w, jul4, 1, tc_user_sells) == aug31);  // kind 1, TeamContract, seller = user club: the window end
    CHECK(round_deadline(w, jul4, 1, pc_cpu_buys) == jul4);     // kind 1, PlayerContract: no test in game kind 9
    CHECK(round_deadline(w, jul4, 2, pc_cpu_buys) == jul4);     // kind 2, buyer a CPU club
    CHECK(round_deadline(w, jul4, 2, pc_user_buys) == aug31);   // kind 2, buyer = user club (probes 96 / 97 / 100)
    CHECK(round_deadline(w, aug31, 1, tc_user_sells) == aug31); // an event-5 day: that day
  }
  auto agreed = [&](World& w, Xorshift128& g, DealsReport* r) {  // flush on 4 July with the asking price held
    add_entry(w, 510000);
    return post_incoming_offer(w, t, deal(675400), jul4, &g, r);
  };
  {  // I3b-2 the flush answers the PlayerContract at once: AnswerAgreesNibble3 (a CPU buyer's PlayerContract) -> 3 with no chance and no
     // draw (session 141: probe 107, 8 of 8, 0 Below(100)); status 3; the TeamContract untouched
    World w = make_world(jul4);
    DealsReport r;
    Xorshift128 g = rng0;
    std::vector<uint32_t> trace;
    g.trace = &trace;
    const IncomingReport in = agreed(w, g, &r);
    CHECK(in.posted && in.issues.empty() && trace.empty() && g.s == rng0.s);
    CHECK(r.answers.size() == 1 && r.answers[0].contract == in.player && r.answers[0].outcome == 3 && r.answers[0].chance == -1 && !r.answers[0].drew);
    CHECK(C(w, in.player)->status == 3 && is_invalid_date(C(w, in.player)->status_date));  // probe 104: status date 0xFFFF
    CHECK(C(w, in.team)->status == 1 && neg(w).rounds.size() == 1 && neg(w).rounds[0].date_b == aug31);
    CHECK(w.deals.lists[1].size() == 1 && w.deals.lists[0].empty() && w.deals.lists[2].empty());  // the kind-2 PC round adds nothing
    CHECK(std::count_if(r.manager_messages.begin(), r.manager_messages.end(), [](auto& m) { return m.first == kManagerMsgIncomingOffer; }) == 1);
    for (const auto& l : w.deals.agent_lists) CHECK(l.empty());
    CHECK(w.deals.agent_posted.size() == 2 && !w.deals.first_unsupported.set());
  }
  {  // I3b-3 the chance does not decide the incoming PlayerContract (session 141): offers whose chance would be 29 or 52 under the old
     // reading are agreed the same way, with no draw and no boundary
    for (int32_t wage : {3000, 3500}) {
      World w = make_world(jul4);
      add_entry(w, 510000);
      pes::scout::PassDeal d = deal(675400);
      d.wage = wage;
      Xorshift128 g = rng_giving(99);
      const Xorshift128 g0 = g;
      std::vector<uint32_t> trace;
      g.trace = &trace;
      DealsReport r;
      const IncomingReport in = post_incoming_offer(w, t, d, jul4, &g, &r);
      CHECK(trace.empty() && g.s == g0.s && r.answers.size() == 1 && r.answers[0].outcome == 3 && !r.answers[0].drew);
      CHECK(C(w, in.player)->status == 3 && !w.deals.first_unsupported.set());
      CHECK(w.deals.station.contracts.size() == 3);  // entry, TC, PC: no counter registered
    }
  }
  auto accept = [&](World& w, const IncomingReport& in, uint32_t day, DealsReport* r) {
    w.date = day;
    w.day = day_of_year(day);
    UserCommand cmd;
    cmd.id = kCmdAcceptOffer;
    cmd.contract_a = in.team;
    cmd.contract_b = in.player;
    Xorshift128 g = rng0;
    return run_user_command(w, t, cmd, r, &g);
  };
  {  // I3b-4 the accept on 10 July: PostDeal_B dates both parts with the activation date (11 July); the mode-0 queue runs it on 11 July
    World w = make_world(jul4);
    Xorshift128 g = rng0;
    const IncomingReport in = agreed(w, g, nullptr);
    const uint32_t jul10 = make_date(2023, 7, 10), jul11 = make_date(2023, 7, 11);
    DealsReport r;
    const CommandReport c = accept(w, in, jul10, &r);
    CHECK(c.result == CommandResult::Done && c.activation == jul11);
    for (uint16_t id : {in.team, in.player}) CHECK(C(w, id)->status == 4 && C(w, id)->status_date == jul11);
    CHECK(std::find(r.station_messages.begin(), r.station_messages.end(), std::make_pair(uint32_t(0x10C0007), uint64_t(in.team))) != r.station_messages.end());
    CHECK(w.deals.queued.size() == 1 && (w.deals.queued[0] == std::vector<uint16_t>{in.team, in.player}));
    CHECK(w.deals.agent_posted.empty() && !w.deals.first_unsupported.set() && w.players[kTarget].team0 == kUser);
    CHECK(w.finance.transfer == 1000000 + 675400);  // the accept's CommitAnswer, once
    // I3b-6 save / resume between the accept and the queued execution equals the uninterrupted run
    World u = load_world(save_career(w)).world;
    CHECK(snap(u, rng0) == snap(w, rng0));
    for (World* x : {&w, &u}) {
      x->date = jul11;
      x->day = day_of_year(jul11);
      std::vector<std::string> iss;
      run_due_user_deals(*x, t, jul11, nullptr, &iss, nullptr);
    }
    CHECK(w.players[kTarget].team0 == kBuyer && w.deals.queued.empty());
    CHECK(snap(u, rng0) == snap(w, rng0));
  }
  {  // I3b-4 the accept on 31 August (event 5: activation today): executed inside the accept
    World w = make_world(jul4);
    Xorshift128 g = rng0;
    const IncomingReport in = agreed(w, g, nullptr);
    // I3b-6 save / resume between the flush and the accept
    World u = load_world(save_career(w)).world;
    CHECK(snap(u, rng0) == snap(w, rng0));
    for (World* x : {&w, &u}) {
      const CommandReport c = accept(*x, in, aug31, nullptr);
      CHECK(c.result == CommandResult::Done && c.activation == aug31);
    }
    CHECK(w.players[kTarget].team0 == kBuyer && w.deals.queued.empty() && C(w, in.player)->status_date == aug31);
    CHECK(snap(u, rng0) == snap(w, rng0));
  }
  if (fails == 0) std::printf("user_incoming_counter: all checks passed\n");
  return fails == 0 ? 0 : 1;
}
