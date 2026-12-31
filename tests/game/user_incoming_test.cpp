// A7 path I, stage I1, internal tests (docs/a7-path-i-criteria-2026-12-12.md section 4; no game data). They pin the port's static reading
// (session 119, probable) and probe 101's one run (deadlines, no CPU answer); they do not verify the game.
//   A1  posting: deadlines (window end; an event-5/8 day; the next window end after the summer window), registrations, one list-1 slot
//       with the TeamContract only, message 46, the PlayerContract registered and in no list, a loan without a PlayerContract.
//   A2  no draw, no agent-list entry, nothing answered on the due date.
//   A3  lapse: kept on the due date, closed the day after (status 2, 0x10C000E, message 118 list 1), unregistered the following day.
//   A4  refusal: CloseSlot on list 1.
//   A5  acceptance (command 2): status 3 and the activation date, finance credit and ledger, the kind-2 round; with the PlayerContract
//       not agreed (this fixture cannot answer it) ProcessDeal does nothing: no boundary, nothing executed (A7 I3b).
//   A6  fail closed: wrong seller, foreign player, ids outside list 1.
//   A7  save / resume between posting and lapse.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "ml/messages.h"
#include "ml/career_values.h"
#include "ml/calendar.h"
#include "ml/explained.h"
#include "ml/going_on.h"
#include "ml/manager_offers.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_incoming.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
// The flush's generator for the incoming PlayerContract's answer (A7 I3b); its state is not checked by the tests that pass it.
static pes::competition::Xorshift128 g_post{{1u, 2u, 3u, 4u}};
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kBuyer = (9u << 14) | 1;
static const uint32_t kTarget = 4;               // a user player
static const int32_t kFee = 675400;              // probe 101's first list-1 offer (id 0x11)
static const int32_t kWage = 42000, kOfferValue = 510000;

// User club (index 0, players 0..19), a CPU club (index 1, players 20..29). Window events 3 (1 July), 5 (31 August), 6 (1 January),
// 8 (31 January); season July 2023 to June 2024.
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
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2024, 1, 1));
  calendar_add(w, 8, make_date(2024, 1, 31));
  return w;
}

static pes::scout::PassDeal transfer_deal() {
  pes::scout::PassDeal d;
  d.player = kTarget;
  d.buyer = kBuyer;
  d.seller = kUser;
  d.transfer = true;
  d.fee = kFee;
  d.contract_end = make_date(2027, 6, 30);
  d.wage = kWage;
  d.offer_value = kOfferValue;
  return d;
}
static pes::scout::PassDeal loan_deal() {
  pes::scout::PassDeal d = transfer_deal();
  d.loan = true;
  d.loan_end = make_date(2024, 6, 30);
  d.fee = 57374;
  return d;
}

// The flush's post (A7 I3b). Session 141 (probe 107, ComAgent_AnswerAgreesNibble3 for a CPU buyer's PlayerContract): the incoming
// PlayerContract is answered 3 with no draw and no chance, so it is agreed on the offer day (status 3, probe 104). The boundary clearing
// below no longer triggers for that answer; it stays for fixtures whose answer would fail closed. The I3b tests call post_incoming_offer
// directly.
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
static bool in_any_list(const World& w, uint16_t id) {
  for (const auto& l : w.deals.lists)
    for (const TrackerSlot& s : l)
      for (const Negotiation& n : s.negotiations)
        for (const Round& r : n.rounds)
          if (r.contract == id) return true;
  return false;
}
static bool has_mgr(const DealsReport& r, uint32_t m, int a) {
  for (auto& [x, y] : r.manager_messages) if (x == m && y == a) return true;
  return false;
}
static bool has_station(const DealsReport& r, uint32_t m, uint64_t a) {
  for (auto& [x, y] : r.station_messages) if (x == m && y == a) return true;
  return false;
}
static std::vector<std::pair<std::string, std::string>> snap(const World& w, const Xorshift128& r) { return world_state::snapshot(w, r); }
static void day(World& w, uint32_t d, DealsReport* r = nullptr) {  // the tracker step then the station step of one date
  w.date = d;
  w.day = day_of_year(d);
  tracker_daily_step(w.deals, d, false, r);
  station_daily_step(w.deals, d, nullptr, nullptr, r);
}

int main() {
  const Xorshift128 rng0{{0x12345678u, 0x9abcdef0u, 0x0fedcba9u, 0x87654321u}};
  const MlTables t;
  const uint32_t jul4 = make_date(2023, 7, 4), aug31 = make_date(2023, 8, 31), sep1 = make_date(2023, 9, 1), sep2 = make_date(2023, 9, 2);
  {  // A1 + A2: a transfer offer on 4 July (probe 101: 4/7 -> 31/8)
    World w = make_world(jul4);
    DealsReport r;
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, &r);
    CHECK(rep.posted && rep.due == aug31 && rep.team != kNoContract && rep.player != kNoContract);
    const Contract* tc = C(w, rep.team);
    const Contract* pc = C(w, rep.player);
    CHECK(tc && tc->kind == kContractTeam && tc->status == 1 && tc->fee == kFee && tc->fee_first == kFee && tc->buyer == kBuyer &&
          tc->subject == kUser && tc->player == kTarget && is_invalid_date(tc->loan_date));
    // Session 141: the PlayerContract is agreed at the flush (AnswerAgreesNibble3, no draw; probe 104 status 3, probe 107 no draw).
    CHECK(pc && pc->kind == kContractPlayer && pc->status == 3 && pc->subject == kTarget && pc->buyer == kBuyer && pc->wage == kWage &&
          pc->end == make_date(2027, 6, 30) && pc->offer_value == kOfferValue);
    CHECK(w.deals.lists[1].size() == 1 && w.deals.lists[1][0].negotiations.size() == 1 && w.deals.lists[0].empty() && w.deals.lists[2].empty());
    const Round& rd = w.deals.lists[1][0].negotiations[0].rounds.at(0);
    CHECK(rd.contract == rep.team && rd.kind == 1 && rd.date_a == jul4 && rd.date_b == aug31);
    CHECK(!in_any_list(w, rep.player));
    CHECK(has_mgr(r, kManagerMsgIncomingOffer, rep.team) && r.manager_messages.size() == 1);
    CHECK(has_station(r, 0x10C0005, rep.team) && has_station(r, 0x10C0005, rep.player));
    CHECK(agent_lists_empty(w.deals));
    // A2: nothing answers the TeamContract on the due date; the generator is not drawn
    Xorshift128 rng = rng0;
    DealsReport r2;
    std::vector<std::string> issues;
    send_due_negotiations(w, t, aug31, rng, &r2, &issues);
    CHECK(rng.s == rng0.s && r2.answers.empty() && C(w, rep.team)->status == 1 && C(w, rep.player)->status == 3);
    // A3: lapse
    DealsReport r3;
    day(w, aug31, &r3);
    CHECK(w.deals.lists[1].size() == 1 && C(w, rep.team)->status == 1 && r3.manager_messages.empty());
    DealsReport r4;
    day(w, sep1, &r4);
    CHECK(C(w, rep.team) && C(w, rep.team)->status == 2 && has_mgr(r4, kManagerMsgSlotClosed, 1) && has_station(r4, kMsgSlotClosed, rep.team));
    CHECK(w.deals.lists[1].empty());
    day(w, sep2);
    CHECK(!C(w, rep.team));
    // A7 I3 (criteria A1): the TeamContract's release closes its group's PlayerContract the same step (ComAgent_OnContractUnregistered)
    CHECK(!C(w, rep.player) && w.deals.agent_posted.empty() && w.deals.station.contracts.empty());
  }
  {  // A1: an offer posted on an event-5 day is due that day; after the summer window the next window end (31 January)
    World w = make_world(aug31);
    CHECK(post_fixture(w, t, transfer_deal(), aug31, nullptr).due == aug31);
    World v = make_world(sep2);
    CHECK(post_fixture(v, t, transfer_deal(), sep2, nullptr).due == make_date(2024, 1, 31));
  }
  {  // A1: a loan registers the TeamContract only, with its loan date
    World w = make_world(jul4);
    DealsReport r;
    const IncomingReport rep = post_fixture(w, t, loan_deal(), jul4, &r);
    CHECK(rep.posted && rep.player == kNoContract && w.deals.station.contracts.size() == 1 && C(w, rep.team)->loan_date == make_date(2024, 6, 30));
    CHECK(w.deals.lists[1].size() == 1 && r.station_messages.size() == 1);
  }
  {  // A4: refusal
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    DealsReport r;
    CHECK(close_slot(w.deals, 1, 0, false, make_date(2023, 7, 10), &r));
    CHECK(C(w, rep.team)->status == 2 && w.deals.lists[1].size() == 1 && w.deals.lists[1][0].negotiations.empty() && has_station(r, kMsgSlotClosed, rep.team));
    day(w, make_date(2023, 7, 11));
    CHECK(w.deals.lists[1].empty() && !C(w, rep.team));
  }
  {  // A5: acceptance on 10 July (window open: activation date = the next day)
    const uint32_t jul10 = make_date(2023, 7, 10);
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    w.date = jul10;
    w.day = day_of_year(jul10);
    UserCommand cmd;
    cmd.id = kCmdAcceptOffer;
    cmd.contract_a = rep.team;
    cmd.contract_b = rep.player;  // the UI may hold it; it is in no list-1 slot, so the command does not answer it
    DealsReport r;
    Xorshift128 rng = rng0;
    w.messages.assign(8, new_message(0xFF));
    w.players[kTarget].stored_value = 0;
    const int32_t value = record_value(w, t.development.rating, kTarget);
    const CommandReport c = run_user_command(w, t, cmd, &r, &rng);
    CHECK(c.result == CommandResult::Done && rng.s == rng0.s);
    CHECK(w.messages[0].id == msg::kSaleAccepted && uint32_t(w.messages[0].a) == kTarget && w.messages[0].w28 == 0 && value > 0 &&
          w.messages[0].w2a == uint16_t(int(float(C(w, rep.team)->fee_first) / float(value) * 100.0f)) && w.messages[1].id == 0xFF);
    // Session 141: the PlayerContract was agreed at the flush, so ProcessDeal's PostDeal_B marks both parts status 4 with the activation
    // date and queues the deal for that date (ExecuteDealList mode 0; probe 104: accepted 29/8, executed 30/8).
    CHECK(C(w, rep.team)->status == 4 && C(w, rep.team)->status_date == make_date(2023, 7, 11) && c.activation == make_date(2023, 7, 11));
    CHECK(C(w, rep.player)->status == 4 && C(w, rep.player)->status_date == make_date(2023, 7, 11));
    CHECK(w.finance.transfer == 1000000 + kFee && w.finance.last_fee == kFee);
    CHECK(w.finance.ledger.size() == 1 && w.finance.ledger[0].amount == kFee && w.finance.ledger[0].kind == 5);
    // The sold player's wage is free from the agreement on (probe 104 run 2, first dump: pending {296, 214,616}, his wage, and the wage
    // commitment + 214,616 beside the last fee 751,212 and the ledger's kind 5).
    CHECK(w.finance.pending.size() == 1 && uint32_t(w.finance.pending[0].ref) == kTarget && w.finance.pending[0].amount == 1000 && w.finance.wage_commit == 1000);
    const auto& rounds = w.deals.lists[1][0].negotiations[0].rounds;
    CHECK(rounds.size() == 2 && rounds[1].contract == rep.team && rounds[1].kind == 2 && rounds[1].date_a == jul10 &&
          rounds[1].date_b == make_date(2023, 7, 11));
    CHECK(has_station(r, 0x10C0005, rep.team));
    // A7 I3b (criteria reading 9, I3b-5): RunDealStep -> ProcessDeal finds every part agreed: no boundary, the deal is queued for the
    // activation date and nothing executes today.
    CHECK(!w.deals.first_unsupported.set() && w.deals.queued.size() == 1);
    CHECK(w.players[kTarget].team0 == kUser);
  }
  {  // The player refuses the buyer (unsignable: about to retire): every contract of the offer is refused (ComAgent_OnCounterOffer
     // 0x140F95500; session 146), the player's is closed today, the user's slot at the next day's step. No draw, no boundary.
    World w = make_world(jul4);
    w.players[kTarget].w13c |= 1u << 26;
    Xorshift128 g = rng0;
    DealsReport r;
    const IncomingReport rep = post_incoming_offer(w, t, transfer_deal(), jul4, &g, &r);
    CHECK(rep.posted && !w.deals.first_unsupported.set() && g.s == rng0.s);
    CHECK(C(w, rep.team) && C(w, rep.team)->status == 2 && !C(w, rep.player));
    CHECK(w.deals.agent_posted.empty() && std::all_of(w.deals.agent_lists.begin(), w.deals.agent_lists.end(), [](const auto& l) { return l.empty(); }));
    CHECK(in_any_list(w, rep.team));
    day(w, make_date(2023, 7, 5));
    CHECK(!in_any_list(w, rep.team) && w.players[kTarget].team0 == kUser && w.deals.queued.empty() && w.finance.ledger.empty());
  }
  {  // A6: fail closed
    World w = make_world(jul4);
    const auto s0 = snap(w, rng0);
    pes::scout::PassDeal d = transfer_deal();
    d.seller = kBuyer;
    CHECK(!post_fixture(w, t, d, jul4, nullptr).posted && snap(w, rng0) == s0);
    d = transfer_deal();
    d.player = 25;  // the CPU club's own player
    CHECK(!post_fixture(w, t, d, jul4, nullptr).posted && snap(w, rng0) == s0);
    d = transfer_deal();
    d.buyer = kUser;
    CHECK(!post_fixture(w, t, d, jul4, nullptr).posted && snap(w, rng0) == s0);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    const auto s1 = snap(w, rng0);
    UserCommand cmd;
    cmd.id = kCmdAcceptOffer;
    cmd.contract_a = rep.player;  // registered, but in no list-1 slot
    CHECK(run_user_command(w, t, cmd, nullptr, nullptr).result == CommandResult::Invalid && snap(w, rng0) == s1);
    cmd.contract_a = 0x777;
    CHECK(run_user_command(w, t, cmd, nullptr, nullptr).result == CommandResult::Invalid && snap(w, rng0) == s1);
  }
  {  // A7: save after posting, load, run both to the day after the unregistration
    World w = make_world(jul4);
    post_fixture(w, t, transfer_deal(), jul4, nullptr);
    post_fixture(w, t, loan_deal(), jul4, nullptr);
    const WorldSave s = load_world(save_career(w));
    World v = s.world;
    CHECK(snap(v, rng0) == snap(w, rng0));
    for (World* x : {&w, &v})
      for (uint32_t d = make_date(2023, 8, 30); !date_before(sep2, d); d = date_from_day_number(day_number(d) + 1)) day(*x, d);
    CHECK(snap(v, rng0) == snap(w, rng0) && w.deals.lists[1].empty());
  }

  // ---- A7 I3: the CPU agent's list 4 and the release path (docs/a7-path-i3-criteria-2026-12-13.md section 4) ----
  auto free_count = [](const World& w, uint16_t id) { return std::count(w.deals.station.free_ids.begin(), w.deals.station.free_ids.end(), id); };
  {  // I3-1 posting: both negotiations on list 4, one group (the TeamContract's), the user club recorded
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    CHECK(w.deals.agent_posted.size() == 2);
    const ContractRef g = reference(*C(w, rep.team));
    CHECK(w.deals.agent_posted[0].negotiation.rounds.at(0).contract == rep.team && w.deals.agent_posted[1].negotiation.rounds.at(0).contract == rep.player);
    CHECK(w.deals.agent_posted[0].group == g && w.deals.agent_posted[1].group == g && w.deals.agent_posted[0].user_club == kUser);
  }
  {  // I3-2 refusal: TeamContract released on the deferred date, the PlayerContract first (released inside the listener), each id freed once
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    CHECK(close_slot(w.deals, 1, 0, false, make_date(2023, 7, 10), nullptr));
    CHECK(C(w, rep.player) && w.deals.agent_posted.size() == 2);  // nothing released before the slot-closed date
    DealsReport r;
    day(w, make_date(2023, 7, 11), &r);
    CHECK(!C(w, rep.team) && !C(w, rep.player) && w.deals.agent_posted.empty());
    const auto& f = w.deals.station.free_ids;
    CHECK(f.size() == 2 && f[0] == rep.player && f[1] == rep.team && free_count(w, rep.team) == 1 && free_count(w, rep.player) == 1);
    CHECK(has_station(r, kMsgUnregistered, rep.player) && has_station(r, kMsgUnregistered, rep.team) && has_station(r, kMsgSlotClosed, rep.player));
    CHECK(!release_contract(w.deals, rep.team) && !release_contract(w.deals, rep.player) && f.size() == 2);  // no second release
  }
  {  // I3-3 a withdrawn TeamContract (status 6): only the purge; the PlayerContract stays registered and on list 4
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    for (Contract& c : w.deals.station.contracts) if (c.id == rep.team) c.status = 6;
    CHECK(release_contract(w.deals, rep.team));
    CHECK(!C(w, rep.team) && C(w, rep.player) && w.deals.agent_posted.size() == 1 && w.deals.agent_posted[0].negotiation.rounds[0].contract == rep.player);
  }
  {  // I3-4 the PlayerContract released first. LABEL_32 of ComAgent_OnContractUnregistered (0x140F93210; PS4 0x1226C50) asks
     // TeamContract_IncludesPlayer (0x140F41B40; PS4 0x12ABEE0), which reads only the ref vector (+0x18, exchange players); the incoming
     // TeamContract's is empty (ComAgent_BuildTeamContractOffer), so step 5 runs: the TeamContract's seller is the user club
     // (RoundUsesWindowEnd kind 1) -> its list-4 negotiation is purged, the contract stays registered with its user-side slot (session 139).
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    CHECK(C(w, rep.team)->members.empty());
    CHECK(release_contract(w.deals, rep.player));
    CHECK(!C(w, rep.player) && C(w, rep.team) && C(w, rep.team)->status == 1 && w.deals.lists[1].size() == 1);
    CHECK(w.deals.agent_posted.empty());
  }
  {  // I3-4b owner guard: the released PlayerContract's player is an exchange player of the group's TeamContract -> nothing else is touched
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    const uint64_t player = C(w, rep.player)->subject;
    for (Contract& c : w.deals.station.contracts) if (c.id == rep.team) c.members = {player};
    CHECK(release_contract(w.deals, rep.player));
    CHECK(!C(w, rep.player) && C(w, rep.team) && C(w, rep.team)->status == 1 && w.deals.lists[1].size() == 1);
    CHECK(w.deals.agent_posted.size() == 1 && w.deals.agent_posted[0].negotiation.rounds[0].contract == rep.team);
  }
  {  // I3-4c the TeamContract's own player (+4) is not an exchange player: another ref in the vector does not guard
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    const uint64_t player = C(w, rep.player)->subject;
    CHECK(C(w, rep.team)->player == uint32_t(player));
    for (Contract& c : w.deals.station.contracts) if (c.id == rep.team) c.members = {player + 1};
    CHECK(release_contract(w.deals, rep.player));
    CHECK(C(w, rep.team) && w.deals.agent_posted.empty());
  }
  {  // I3-5 a collected PlayerContract with status 4 (agreed) is only purged, never closed
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    for (Contract& c : w.deals.station.contracts) if (c.id == rep.player) c.status = 4;
    CHECK(release_contract(w.deals, rep.team));
    CHECK(!C(w, rep.team) && C(w, rep.player) && C(w, rep.player)->status == 4 && w.deals.agent_posted.empty());
  }
  {  // I3-6 competing offers for the same player and an offer for another: each release takes only its own group
    World w = make_world(jul4);
    Team other;  // a second held CPU club as the competing buyer
    other.handle = (11u << 14) | 2;
    other.kind = 1;
    w.teams.push_back(other);
    pes::scout::PassDeal d2 = transfer_deal();
    d2.buyer = other.handle;
    pes::scout::PassDeal d3 = transfer_deal();
    d3.player = 5;
    const IncomingReport a = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    const IncomingReport b = post_fixture(w, t, d2, jul4, nullptr);
    const IncomingReport c = post_fixture(w, t, d3, jul4, nullptr);
    CHECK(a.posted && b.posted && c.posted && w.deals.agent_posted.size() == 6);
    CHECK(release_contract(w.deals, a.team));
    CHECK(!C(w, a.team) && !C(w, a.player) && C(w, b.team) && C(w, b.player) && C(w, c.team) && C(w, c.player) && w.deals.agent_posted.size() == 4);
    CHECK(release_contract(w.deals, c.team));
    CHECK(!C(w, c.player) && C(w, b.team) && C(w, b.player) && w.deals.agent_posted.size() == 2);
  }
  {  // I3-7 id reuse: a later offer takes the freed ids; the old group's reference does not match the new group
    World w = make_world(jul4);
    const IncomingReport a = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    const ContractRef ga = reference(*C(w, a.team));
    CHECK(release_contract(w.deals, a.team));
    const IncomingReport b = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    CHECK((b.team == a.player || b.team == a.team) && (b.player == a.player || b.player == a.team));
    CHECK(w.deals.agent_posted.size() == 2 && !(w.deals.agent_posted[0].group == ga) && !live(w.deals.station, ga));
  }
  {  // I3-8 acceptance: the accepted deal stays registered and referenced by list 4 until it executes (session 141: both parts agreed,
     // PostDeal_B status 4, queued for the activation date)
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    w.date = make_date(2023, 7, 10);
    w.day = day_of_year(w.date);
    UserCommand cmd;
    cmd.id = kCmdAcceptOffer;
    cmd.contract_a = rep.team;
    run_user_command(w, t, cmd, nullptr, nullptr);
    CHECK(C(w, rep.team) && C(w, rep.team)->status == 4 && C(w, rep.player) && w.deals.queued.size() == 1);
  }
  {  // I3-9 a loan (TeamContract only): its release has no group member to close
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, loan_deal(), jul4, nullptr);
    CHECK(w.deals.agent_posted.size() == 1 && release_contract(w.deals, rep.team) && w.deals.agent_posted.empty() && w.deals.station.contracts.empty());
  }
  {  // I3-10 save / resume before and after the release: same state, same continuation; the previous save version is refused elsewhere
    World w = make_world(jul4);
    const IncomingReport rep = post_fixture(w, t, transfer_deal(), jul4, nullptr);
    close_slot(w.deals, 1, 0, false, make_date(2023, 7, 10), nullptr);
    World v = load_world(save_career(w)).world;  // before the release date
    CHECK(snap(v, rng0) == snap(w, rng0) && v.deals.agent_posted.size() == 2);
    for (World* x : {&w, &v}) day(*x, make_date(2023, 7, 11));
    CHECK(snap(v, rng0) == snap(w, rng0) && !C(v, rep.player));
    World u = load_world(save_career(w)).world;  // after it
    CHECK(snap(u, rng0) == snap(w, rng0) && u.deals.agent_posted.empty());
  }
  {  // What is asked before time goes on: bids that cannot be refused (0x140B85A50), then the days of the manager's offers (0x140B85170)
    using Kind = GoingOnQuestion::Kind;
    const auto asks = [&](const World& w, GoingOn how) { const auto q = before_going_on(w, t, how); return q ? q->text.text : 0u; };
    const auto with_bid = [&](int32_t release_fee, uint8_t entry, const pes::scout::PassDeal& deal) {
      World w = make_world(jul4);
      Contract own;
      own.kind = kContractPlayer;
      own.buyer = kUser;
      own.subject = own.player = kTarget;
      own.end = make_date(2027, 6, 30);
      own.offer_value = release_fee;
      const uint16_t id = register_contract(w.deals.station, own, 5);
      w.deals.entries.push_back(reference(*find_contract(w.deals.station, id)));
      w.deals.entries_known = true;
      if (entry) w.deals.entry_state[kTarget] = entry;
      post_fixture(w, t, deal, jul4, nullptr);
      return w;
    };
    CHECK(asks(with_bid(kFee + 1, 0, transfer_deal()), GoingOn::day) == 0);   // below the release fee
    CHECK(asks(with_bid(0, 0, transfer_deal()), GoingOn::day) == 0);          // none agreed
    CHECK(asks(with_bid(1, 0, loan_deal()), GoingOn::day) == 0);              // a loan has none
    World w = with_bid(kFee, 0, transfer_deal());
    for (const GoingOn how : {GoingOn::day, GoingOn::match, GoingOn::hour}) CHECK(asks(w, how) == 14877174);
    CHECK(before_going_on(w, t, GoingOn::day)->kind == Kind::sales && (before_going_on(w, t, GoingOn::day)->players == std::vector<uint32_t>{kTarget}));
    Xorshift128 rng = rng0;
    CHECK(accept_forced_sales(w, t, rng) && talks_state(w, 1, kTarget) == TalksState::agreed && w.finance.last_fee == kFee);
    CHECK(asks(w, GoingOn::day) == 0 && w.deals.entry_state.empty());

    pes::scout::PassDeal free = transfer_deal();
    free.fee = 0;
    CHECK(asks(with_bid(kFee, 0, free), GoingOn::day) == 0);
    CHECK(asks(with_bid(kFee, 1, free), GoingOn::day) == 0);   // he only asks for a new contract
    for (const uint8_t entry : {uint8_t(2), uint8_t(3)}) CHECK(asks(with_bid(kFee, entry, free), GoingOn::day) == 14877198);

    // 30 June: the club he manages next. A nation: 4 August, not in the career's first year.
    World m = make_world(make_date(2024, 6, 30));
    calendar_add(m, 26, m.date);
    CHECK(asks(m, GoingOn::day) == 17694847 && asks(m, GoingOn::match) == 0 && asks(m, GoingOn::hour) == 0);
    m.manager_offers.chosen_club = kUser;
    CHECK(asks(m, GoingOn::day) == 17694847);
    m.manager_offers.chosen_club = kBuyer;
    CHECK(asks(m, GoingOn::day) == 17694848 && (before_going_on(m, t, GoingOn::day)->text.values == std::vector<TextValue>{{TextValue::Kind::Team, kBuyer}}));
    World n = make_world(make_date(2023, 8, 4));
    calendar_add(n, 12, n.date);
    n.season_start = make_date(2022, 8, 1);
    CHECK(asks(n, GoingOn::day) == 17694852);
    n.manager_offers.chosen_nation = kBuyer;
    CHECK(asks(n, GoingOn::day) == 17694851);
    n.season_start = make_date(2023, 8, 1);
    CHECK(asks(n, GoingOn::day) == 0);
    // Without a club, on the last day of the offers.
    World d = make_world(make_date(2024, 6, 30));
    calendar_add(d, 25, d.date);
    d.job.dismissed = true;
    CHECK(asks(d, GoingOn::day) == 18219646 && before_going_on(d, t, GoingOn::day)->kind == Kind::choose_club);
    d.manager_offers.chosen_club = kBuyer;
    CHECK(asks(d, GoingOn::day) == 0);
  }
  {  // What the staff explains, once in a career
    World w = make_world(jul4);
    CHECK(menu_explanation(w) == Explained::welcome);
    set_explained(w, Explained::welcome);
    CHECK(!menu_explanation(w) && !was_explained(w, Explained::search));
    w.messages.assign(2, new_message(msg::kPlayerJoined));
    for (auto& m : w.messages) m.w28 = 0, m.w2a = 3;   // from the youth team
    CHECK(!menu_explanation(w));
    w.messages[1].w2a = 0;
    CHECK(menu_explanation(w) == Explained::signing);
    CHECK(was_explained(load_world(save_career(w)).world, Explained::welcome));
    w.job.dismissed = true;
    CHECK(menu_explanation(w) == Explained::no_club);
  }
  if (fails == 0) std::printf("user_incoming: all checks passed\n");
  return fails == 0 ? 0 : 1;
}
