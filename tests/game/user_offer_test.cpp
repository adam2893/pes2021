// A7 path U1, game vector (docs/a7-path-u1-criteria-2026-12-10.md): the probe 98 user offer for Alphonso Davies (record 0x36E7, id 0x1FBA9,
// Bayern 0x1FC1E7) on 29 August 2022, run A dump 9 (private-reference/probe98/run98a.log) against the port on the run A EditData dump
// (edit98a_d1.bin). Captured: TeamContract fee 338,470 (+0xC and +0x10); PlayerContract end 31 August 2023, wage 43,817, offer value
// 657,599; both rounds {kind 1, 29 Aug 2022, 31 Aug 2022}; offer-table entry 0 {Davies, 657,599, flag 1}; list 0; ids in draft order.
// The scout records are not in EditData: the table's flag 1 says the player was scouted, so the test seeds one scout slot with him (the
// fee's 0.7 factor then applies; the fee without it is printed as the counter-check). Needs PES_DATA and PES_PRIVATE (skips with 77).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <optional>
#include <array>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/negotiation_view.h"
#include "ml/offer_sheet.h"
#include "ml/career_values.h"
#include "ml/user_commands.h"
#include "ml/world_save.h"
#include "ml/world_state.h"
#include "ml/user_offer.h"
#include "ml/user_renewal.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/day_calendar.h"

using namespace pes;
using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static uint32_t add_days(uint32_t d, int n) { return date_from_day_number(day_number(d) + n); }

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto d98 = slurp(std::string(priv) + "/probe98/edit98a_d1.bin");
  if (d98.empty()) { std::printf("probe 98 dump missing: skipped\n"); return 77; }
  const MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  World w = platform::load_ml_world(d98);
  constexpr uint32_t kDavies = 0x36E7, kDaviesId = 0x1FBA9, kBayern = 0x1FC1E7;
  std::printf("dump date %04d-%02d-%02d, manager club %08x, Davies team0 %08x age %d nibble %u f147 %02x\n", date_year(w.date), date_month(w.date),
              date_day(w.date), w.manager_club, w.players[kDavies].team0, w.players[kDavies].age, w.players[kDavies].w13c & 0xF, w.players[kDavies].f147);
  CHECK(w.date == make_date(2022, 8, 29));
  CHECK(w.players[kDavies].id30 == kDaviesId && w.players[kDavies].team0 == kBayern);

  std::vector<std::string> issues;
  scout::DayCalendar cal(w, false, issues);
  const int32_t value_buyer = offer_value(w, t, kDavies, w.manager_club), value_seller = offer_value(w, t, kDavies, kBayern);
  std::printf("offer value: buyer %d (bonus %d), seller %d (bonus %d); want 657599\n", value_buyer, offer_value_bonus(w, t, kDavies, w.manager_club),
              value_seller, offer_value_bonus(w, t, kDavies, kBayern));
  CHECK(value_buyer == 657599);
  CHECK(value_seller == 657599);
  const int32_t wage = offer_wage(w, t.development, kDavies, w.manager_club);
  std::printf("wage %d; want 43817\n", wage);
  CHECK(wage == 43817);
  const auto deadline = offer_round_deadline(w, cal, w.date, issues);
  CHECK(deadline && *deadline == make_date(2022, 8, 31));
  const auto fee_unscouted = offer_transfer_fee(w, t, cal, kDavies, w.manager_club, kBayern, false, false, w.date, issues);

  w.scout.emplace();
  w.scout->records[0].slots[0].ref = uint64_t(kDavies) | uint64_t(kDaviesId) << 32;
  const auto fee = offer_transfer_fee(w, t, cal, kDavies, w.manager_club, kBayern, false, false, w.date, issues);
  std::printf("fee scouted %d, unscouted %d; want 338470\n", fee ? *fee : -1, fee_unscouted ? *fee_unscouted : -1);
  CHECK(fee && *fee == 338470);

  DealsReport r;
  UserCommand cmd;
  cmd.id = kCmdOfferTransfer;
  cmd.player = kDavies;
  cmd.player_id = kDaviesId;
  cmd.buyer = w.manager_club;
  cmd.seller = kBayern;
  const CommandReport rep = run_user_command(w, t, cmd, &r);
  for (const auto& s : rep.issues) std::printf("  issue: %s\n", s.c_str());
  CHECK(rep.result == CommandResult::Done && rep.contracts.size() == 2);
  if (rep.contracts.size() == 2) {
    const Contract* tc = find_contract(w.deals.station, rep.contracts[0]);
    const Contract* pc = find_contract(w.deals.station, rep.contracts[1]);
    CHECK(tc && tc->kind == kContractTeam && tc->fee == 338470 && tc->fee_first == 338470 && tc->subject == kBayern && tc->player == kDavies &&
          is_invalid_date(tc->loan_date) && !tc->resell && tc->status == 1);
    // U2e: the submit's option prune (0x140F07DB0) removes the default ResellOption and the four value-0 bonus options (probe 101: the
    // committed TC and PC hold no option).
    CHECK(pc && pc->kind == kContractPlayer && pc->end == make_date(2023, 8, 31) && pc->wage == 43817 && pc->offer_value == 657599 && pc->status == 1);
    CHECK(pc && pc->options == (std::array<int32_t, 4>{}) && pc->option_fixed == (std::array<bool, 4>{}));
    CHECK(w.deals.lists[0].size() == 1 && w.deals.lists[0][0].negotiations.size() == 2);
    for (const Negotiation& n : w.deals.lists[0][0].negotiations)
      CHECK(n.rounds.size() == 1 && n.rounds[0].kind == 1 && n.rounds[0].date_a == make_date(2022, 8, 29) && n.rounds[0].date_b == make_date(2022, 8, 31));
  }
  CHECK(w.deals.offers[0].ref == (uint64_t(kDavies) | uint64_t(kDaviesId) << 32) && w.deals.offers[0].cap == 657599 && w.deals.offers[0].scouted == 1);
  CHECK(w.deals.offers[1].empty());

  // ---------------- Scenarios on the same world (internal tests: the port's static reading, not new game evidence) ----------------
  const World base = platform::load_ml_world(d98);
  auto seeded = [&](const std::vector<uint32_t>& scouted) {
    World x = base;
    x.scout.emplace();
    for (size_t k = 0; k < scouted.size() && k < 16; ++k) x.scout->records[0].slots[k].ref = uint64_t(scouted[k]) | uint64_t(x.players[scouted[k]].id30) << 32;
    return x;
  };
  auto offer = [&](World& x, int id, uint32_t p, uint32_t seller, DealsReport* rr = nullptr, competition::Xorshift128* rng = nullptr) {
    UserCommand c;
    c.id = id; c.player = p; c.player_id = x.players[p].id30; c.buyer = x.manager_club; c.seller = seller;
    return run_user_command(x, t, c, rr, rng);
  };
  const competition::Xorshift128 rng0{{0x12345678u, 0x9abcdef0u, 0x0badf00du, 0xdeadbeefu}};
  auto snap = [&](const World& x) { return world_state::snapshot(x, rng0); };
  auto same_except_deals = [&](const World& a, const World& b) {
    const auto sa = snap(a), sb = snap(b);
    std::vector<std::pair<std::string, std::string>> fa, fb;
    for (const auto& e : sa) if (e.first.rfind("user_", 0) != 0 && e.first != "all") fa.push_back(e);
    for (const auto& e : sb) if (e.first.rfind("user_", 0) != 0 && e.first != "all") fb.push_back(e);
    return fa == fb;
  };
  // CPU-club players of a few clubs: not waived / waived, outside the user club.
  std::vector<uint32_t> plain, waived;
  {
    World x = seeded({});
    std::vector<std::string> iss;
    scout::DayCalendar c(x, false, iss);
    for (uint32_t i = 0; i < x.players.size() && (plain.size() < 8 || waived.empty()); ++i) {
      const Player& pl = x.players[i];
      if (pl.id30 == 0 || pl.team0 == x.manager_club || pl.team0 == 0xFFFFFFFFu || !x.team_of(pl.team0) || on_loan(pl) || i == kDavies) continue;
      const bool wv = scout::transfer_fee_waived(x, c, i, x.date, iss);
      if (wv && waived.empty() && (pl.w13c & 0xF) != 3) waived.push_back(i);
      else if (!wv && (pl.w13c & 0xF) == 0 && plain.size() < 8) plain.push_back(i);
    }
  }
  CHECK(plain.size() == 8 && waived.size() == 1);
  std::printf("event dates 24 %08x, 25 %08x\n", calendar_event_date(base, 24).value_or(0), calendar_event_date(base, 25).value_or(0));

  // U1-2 / RNG: a successful offer changes only the user_* components; the generator passed is not drawn.
  {
    World x = seeded({kDavies});
    const World before = x;
    competition::Xorshift128 g = rng0;
    const auto rep2 = offer(x, kCmdOfferTransfer, kDavies, kBayern, nullptr, &g);
    CHECK(rep2.result == CommandResult::Done && g.s == rng0.s && same_except_deals(before, x));
  }
  // Repeated offers: a second entry is added (no same-ref check), with the first entry's cap and flag (both read through it).
  {
    World x = seeded({kDavies});
    offer(x, kCmdOfferTransfer, kDavies, kBayern);
    x.scout->records[0].slots[0] = scout::ScoutEntry{};  // no longer a scout result: the flag now comes from the table
    const auto rep2 = offer(x, kCmdOfferTransferB, kDavies, kBayern);
    CHECK(rep2.result == CommandResult::Done && rep2.contracts.size() == 2);
    CHECK(x.deals.offers[1].ref == x.deals.offers[0].ref && x.deals.offers[1].cap == 657599 && x.deals.offers[1].scouted == 1);
    CHECK(x.deals.lists[0].size() == 2);
    if (const Contract* c2 = rep2.contracts.empty() ? nullptr : find_contract(x.deals.station, rep2.contracts[0])) CHECK(c2->fee == 338470);
  }
  // Capacity: five offers fill the table; a sixth is submitted (slot and contracts) and writes no entry.
  {
    World x = seeded({});
    for (int k = 0; k < 6; ++k) {
      const auto rk = offer(x, kCmdOfferTransfer, plain[size_t(k)], x.players[plain[size_t(k)]].team0);
      CHECK(rk.result == CommandResult::Done);
    }
    CHECK(x.deals.lists[0].size() == 6);
    for (size_t k = 0; k < 5; ++k) CHECK(uint16_t(x.deals.offers[k].ref) == uint16_t(plain[k]) && x.deals.offers[k].scouted == 0);
    bool sixth = false;
    for (const auto& e : x.deals.offers) sixth = sixth || uint16_t(e.ref) == uint16_t(plain[5]);
    CHECK(!sixth);
    // close_slot (list 0) clears the slot subject's entry; an event-31 day step clears all.
    CHECK(close_slot(x.deals, 0, 0, true, x.date));
    CHECK(x.deals.offers[0].empty() && !x.deals.offers[1].empty());
    tracker_daily_step(x.deals, add_days(x.date, 1), true);
    CHECK(x.deals.offers_empty());
  }
  // Scouted vs unscouted for the same player: factor 0.7 (double) only when scouted.
  {
    World a = seeded({}), b = seeded({plain[6]});
    std::vector<std::string> iss;
    scout::DayCalendar ca(a, false, iss), cb(b, false, iss);
    const uint32_t p = plain[6], sel = a.players[p].team0;
    const auto fa = offer_transfer_fee(a, t, ca, p, a.manager_club, sel, false, false, a.date, iss);
    const auto fb = offer_transfer_fee(b, t, cb, p, b.manager_club, sel, false, false, b.date, iss);
    CHECK(fa && fb && *fb == int32_t(double(*fa) * 0.7));
    std::printf("plain player %u: fee unscouted %d, scouted %d\n", p, fa ? *fa : -1, fb ? *fb : -1);
  }
  // Fee waived: PlayerContract only, list 0, an offer-table entry; a waived loan submits nothing.
  {
    World x = seeded({});
    const World before = x;
    const auto rw = offer(x, kCmdOfferTransfer, waived[0], x.players[waived[0]].team0);
    CHECK(rw.result == CommandResult::Done && rw.contracts.size() == 1);
    if (!rw.contracts.empty()) { const Contract* c = find_contract(x.deals.station, rw.contracts[0]); CHECK(c && c->kind == kContractPlayer && c->options == (std::array<int32_t, 4>{})); }
    CHECK(uint16_t(x.deals.offers[0].ref) == uint16_t(waived[0]));
    World y = seeded({});
    const auto rl = offer(y, kCmdOfferLoan, waived[0], y.players[waived[0]].team0);
    CHECK(rl.result == CommandResult::Done && rl.contracts.empty() && y.deals.lists[0].empty() && y.deals.offers_empty() && same_except_deals(before, y));
  }
  // Loans (A7 path L): loan end from Calendar_LoanEndDate; buy-out value = fee(no loan) - fee(loan); the buy-out contract ends on event 5's
  // day two years on (29 August is on or before 31 August). A1, buy-out not enabled (probe 100): the prune removes the option and its held
  // PlayerContract, one TeamContract with no option is registered. A2, enabled (probe 102): the held PlayerContract (the command's wage, no
  // option) then the TeamContract with one BuyOutOption naming it, both in one list-0 slot, PlayerContract first.
  auto loan_offer = [&](World& x, int id, uint32_t p, uint32_t seller, bool enable, std::optional<int32_t> value, std::optional<int32_t> wage) {
    UserCommand c;
    c.id = id; c.player = p; c.player_id = x.players[p].id30; c.buyer = x.manager_club; c.seller = seller;
    c.buyout = enable; c.buyout_value = value; c.buyout_wage = wage;
    return run_user_command(x, t, c, nullptr, nullptr);
  };
  for (int cmdid : {kCmdOfferLoan, kCmdOfferShortLoan}) {
    World x = seeded({});
    const uint32_t p = plain[7], sel = x.players[p].team0;
    std::vector<std::string> iss;
    scout::DayCalendar c(x, false, iss);
    const int n = cmdid == kCmdOfferShortLoan ? 1 : 2;
    const auto we = next_contract_window_end(x, add_days(x.date, -1));
    const auto le = we ? loan_end_date(x, n, *we) : std::nullopt;
    const auto f0 = offer_transfer_fee(x, t, c, p, x.manager_club, sel, false, false, x.date, iss);
    const auto f1 = offer_transfer_fee(x, t, c, p, x.manager_club, sel, true, n == 1, x.date, iss);
    const auto rl = offer(x, cmdid, p, sel);
    CHECK(rl.result == CommandResult::Done && rl.contracts.size() == 1 && we && le && f0 && f1);
    if (rl.contracts.size() == 1 && le && f0 && f1) {
      const Contract* tc = find_contract(x.deals.station, rl.contracts[0]);
      CHECK(tc && tc->kind == kContractTeam && tc->loan_date == *le && tc->fee == *f1 && !tc->buyout && !tc->resell);
      CHECK(x.deals.lists[0].back().negotiations.size() == 1 && x.deals.station.contracts.size() == 1);
      std::printf("loan n=%d: window end %04d-%02d-%02d, loan end %04d-%02d-%02d, fee %d\n", n, date_year(*we), date_month(*we), date_day(*we),
                  date_year(*le), date_month(*le), date_day(*le), *f1);
    }
    // A2: enabled with the builder's value and a wage of the user's
    World y = seeded({});
    const auto ry = loan_offer(y, cmdid, p, sel, true, std::nullopt, 55047);
    CHECK(ry.result == CommandResult::Done && ry.contracts.size() == 2 && f0 && f1);
    if (ry.contracts.size() == 2 && f0 && f1) {
      const Contract* pc = find_contract(y.deals.station, ry.contracts[0]);
      const Contract* tc = find_contract(y.deals.station, ry.contracts[1]);
      CHECK(pc && pc->kind == kContractPlayer && pc->status == 1 && pc->subject == p && pc->buyer == y.manager_club && pc->wage == 55047 &&
            pc->end == make_date(2024, 8, 31) && pc->options == (std::array<int32_t, 4>{}));
      CHECK(tc && tc->kind == kContractTeam && tc->buyout && tc->buyout->held == ry.contracts[0] && tc->buyout->byte_10 == 0 &&
            tc->buyout->value == int32_t(uint32_t(*f0) - uint32_t(*f1)) && tc->buyout->wage == 55047 && !tc->resell);
      CHECK(y.deals.lists[0].size() == 1 && y.deals.lists[0][0].negotiations.size() == 2 &&
            y.deals.lists[0][0].negotiations[0].rounds.front().contract == ry.contracts[0] &&
            y.deals.lists[0][0].negotiations[1].rounds.front().contract == ry.contracts[1]);
    }
    // The next offer after the club's answer (session 146; 0x140F006C0, 0x140F78EA0): the option of the last round is copied with its
    // PlayerContract's terms into the draft's own copy; an option of an earlier round comes back switched off; none at all: a new one.
    if (ry.contracts.size() == 2 && f0 && f1) {
      auto answered = [](World& w) {  // each negotiation gets the club's kind-2 round on its last contract
        for (Negotiation& g : w.deals.lists[0].back().negotiations)
          if (g.rounds.back().kind == 1) g.rounds.push_back(Round{g.rounds.back().contract, 2, w.date, w.date});
      };
      auto again = [&](World& w, std::optional<bool> on, std::optional<int32_t> value, std::optional<int32_t> wage) {
        answered(w);
        ReOffer ro;
        ro.slot = w.deals.lists[0].size() - 1;
        ro.fee = *f1 + 1000;
        ro.buyout = on; ro.buyout_value = value; ro.buyout_wage = wage;
        return run_user_reoffer(w, t, ro);
      };
      auto con = [](const World& w, uint16_t id) { return find_contract(w.deals.station, id); };
      const int32_t bv = int32_t(uint32_t(*f0) - uint32_t(*f1));
      const World y0 = y;
      World a1 = y0;
      const auto r1 = again(a1, std::nullopt, std::nullopt, std::nullopt);
      CHECK(r1.result == OfferReport::Result::Done && r1.contracts.size() == 2);
      if (r1.contracts.size() == 2) {
        const Contract *pc = con(a1, r1.contracts[0]), *tc = con(a1, r1.contracts[1]);
        CHECK(pc && pc->kind == kContractPlayer && pc->wage == 55047 && pc->status == 1 && r1.contracts[0] != ry.contracts[0]);
        CHECK(tc && tc->fee == *f1 + 1000 && tc->buyout && tc->buyout->held == r1.contracts[0] && tc->buyout->value == bv && tc->buyout->wage == 55047);
        CHECK(con(a1, ry.contracts[1])->buyout->held == ry.contracts[0]);  // the first offer keeps its own
        const auto& g = a1.deals.lists[0].back().negotiations;
        CHECK(g.size() == 2 && g[0].rounds.size() == 3 && g[1].rounds.size() == 3 && g[0].rounds.back().contract == r1.contracts[0] &&
              g[1].rounds.back().contract == r1.contracts[1] && g[1].rounds.back().kind == 1);
      }
      const auto r2 = again(a1, false, std::nullopt, std::nullopt);  // switched off: the loan alone
      CHECK(r2.contracts.size() == 1 && con(a1, r2.contracts[0])->kind == kContractTeam && !con(a1, r2.contracts[0])->buyout);
      CHECK(a1.deals.lists[0].back().negotiations[0].rounds.size() == 4 && a1.deals.lists[0].back().negotiations[1].rounds.size() == 5);
      const World a2 = a1;
      CHECK(again(a1, std::nullopt, std::nullopt, std::nullopt).contracts.size() == 1);  // an earlier round's option stays off
      World a3 = a2;
      const auto r3 = again(a3, true, bv + 5, 60000);
      CHECK(r3.contracts.size() == 2 && con(a3, r3.contracts[0])->wage == 60000 && con(a3, r3.contracts[1])->buyout->value == bv + 5 &&
            con(a3, r3.contracts[1])->buyout->held == r3.contracts[0] && con(a3, r3.contracts[1])->buyout->wage == 60000);
      World x1 = x;  // a loan offered without the buy-out, then with it
      const auto r4 = again(x1, true, std::nullopt, std::nullopt);
      CHECK(r4.contracts.size() == 2 && con(x1, r4.contracts[0])->kind == kContractPlayer && con(x1, r4.contracts[1])->buyout &&
            con(x1, r4.contracts[1])->buyout->value == bv && con(x1, r4.contracts[1])->buyout->held == r4.contracts[0] &&
            con(x1, r4.contracts[0])->end == make_date(2024, 8, 31));
      const auto& g4 = x1.deals.lists[0].back().negotiations;
      CHECK(g4.size() == 2 && g4[0].rounds.back().contract == r4.contracts[1] && g4[1].rounds.size() == 1 && g4[1].rounds[0].contract == r4.contracts[0]);
      World bad = y0;
      answered(bad);
      const auto s0 = snap(bad);
      ReOffer ro;
      ro.wage = 1;
      ro.slot = bad.deals.lists[0].size() - 1;
      CHECK(run_user_reoffer(bad, t, ro).result == OfferReport::Result::Invalid && snap(bad) == s0);
    }
    // enabled with value 0: pruned as in A1
    World z = seeded({});
    const auto rz = loan_offer(z, cmdid, p, sel, true, 0, std::nullopt);
    CHECK(rz.result == CommandResult::Done && rz.contracts.size() == 1 && z.deals.station.contracts.size() == 1 &&
          !z.deals.station.contracts[0].buyout);
  }
  // Buy-out terms on a transfer, or negative terms: Invalid, nothing changes.
  {
    World x = seeded({});
    const auto s0 = snap(x);
    const uint32_t p = plain[7], sel = x.players[p].team0;
    CHECK(loan_offer(x, kCmdOfferTransfer, p, sel, true, std::nullopt, std::nullopt).result == CommandResult::Invalid);
    CHECK(loan_offer(x, kCmdOfferLoan, p, sel, true, -1, std::nullopt).result == CommandResult::Invalid);
    CHECK(loan_offer(x, kCmdOfferLoan, p, sel, true, std::nullopt, -5).result == CommandResult::Invalid);
    CHECK(snap(x) == s0);
  }
  // Invalid and unsupported commands change nothing.
  {
    World x = seeded({});
    const auto before = snap(x);
    UserCommand c;
    c.id = kCmdOfferTransfer; c.player = plain[0]; c.player_id = x.players[plain[0]].id30 + 1; c.buyer = x.manager_club; c.seller = x.players[plain[0]].team0;
    CHECK(run_user_command(x, t, c, nullptr).result == CommandResult::Invalid);
    c.player_id = x.players[plain[0]].id30; c.buyer = c.seller;
    CHECK(run_user_command(x, t, c, nullptr).result == CommandResult::Unsupported);
    c.id = 0x11; c.buyer = x.manager_club;  // case 0x11: not ported
    CHECK(run_user_command(x, t, c, nullptr).result == CommandResult::Unsupported);
    CHECK(snap(x) == before);
    World y = base;  // no scout records held
    const auto by = snap(y);
    c.id = kCmdOfferTransfer;
    CHECK(run_user_command(y, t, c, nullptr).result == CommandResult::Unsupported && snap(y) == by);
  }
  // Window boundaries of the round deadline (UserOffer_RoundDeadline) and the 1.3 factor on an event-5 day.
  {
    World x = seeded({});
    std::vector<std::string> iss;
    scout::DayCalendar c(x, false, iss);
    const auto at = [&](uint32_t d) { const auto r2 = offer_round_deadline(x, c, d, iss); return r2 ? *r2 : 0u; };
    CHECK(at(make_date(2022, 8, 10)) == make_date(2022, 8, 13));  // open, far from the end: + 3
    CHECK(at(make_date(2022, 8, 30)) == make_date(2022, 8, 31));  // open: capped at the window end
    CHECK(at(make_date(2022, 8, 31)) == make_date(2022, 8, 31));
    const uint32_t closed = at(make_date(2022, 10, 10));
    std::printf("deadline from 10 Oct 2022 (window closed): %04d-%02d-%02d\n", date_year(closed), date_month(closed), date_day(closed));
    CHECK(closed != 0 && !date_before(closed, make_date(2022, 10, 13)));
    // settings audit S131-2: with the stops setting > 1 an open-window deadline walks on from date + 3 to +0x1789474 + setting days or
    // the first status-2 day (within 365 steps), then the window-end cap.
    {
      World s = x;
      s.duty_from = make_date(2022, 8, 9);
      s.transfer_stops = 5;  // walk target 14 August
      const auto r5 = offer_round_deadline(s, c, make_date(2022, 8, 10), iss);
      CHECK(r5 && (*r5 == make_date(2022, 8, 13) || *r5 == make_date(2022, 8, 14)));
      s.duty_from = make_date(2022, 8, 8);  // target 13 August = date + 3: the walk stops at once
      CHECK(offer_round_deadline(s, c, make_date(2022, 8, 10), iss) == make_date(2022, 8, 13));
      s.duty_from = make_date(2022, 8, 9);
      s.transfer_stops = 31;  // target 9 September, after the window end: capped at 31 August unless a status-2 day comes first
      const auto r31 = offer_round_deadline(s, c, make_date(2022, 8, 10), iss);
      CHECK(r31 && !date_before(*r31, make_date(2022, 8, 13)) && !date_before(make_date(2022, 8, 31), *r31));
      s.transfer_stops = 1;  // no walk (the setting must be above 1): + 3 as with 0
      CHECK(offer_round_deadline(s, c, make_date(2022, 8, 10), iss) == make_date(2022, 8, 13));
    }
    World e = seeded({});
    e.date = make_date(2022, 8, 31);
    e.day = day_of_year(e.date);
    scout::DayCalendar ce(e, false, iss);
    const auto f5 = offer_transfer_fee(e, t, ce, plain[6], e.manager_club, e.players[plain[6]].team0, false, false, e.date, iss);
    const auto f4 = offer_transfer_fee(x, t, c, plain[6], x.manager_club, x.players[plain[6]].team0, false, false, x.date, iss);
    std::printf("event-5 day fee %d vs 29 Aug %d\n", f5 ? *f5 : -1, f4 ? *f4 : -1);
    CHECK(day_has_event(e, e.date, 5) && !day_has_event(x, x.date, 5) && !day_has_event(x, x.date, 8));
    // A player with no cap (state nibble 3 excluded; no +0x144 bit 30, older than 24, no regulation 19 / 80): the 1.3 factor shows.
    uint32_t q = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < x.players.size() && q == 0xFFFFFFFFu; ++i) {
      const Player& pl = x.players[i];
      if (pl.id30 == 0 || pl.team0 == x.manager_club || !x.team_of(pl.team0) || on_loan(pl) || (pl.w13c & 0xF) != 0) continue;
      const auto cp = offer_fee_cap(x, t, i, pl.team0);
      if (cp && *cp == 0 && !scout::transfer_fee_waived(x, c, i, x.date, iss)) q = i;
    }
    CHECK(q != 0xFFFFFFFFu);
    if (q != 0xFFFFFFFFu) {
      const auto g5 = offer_transfer_fee(e, t, ce, q, e.manager_club, e.players[q].team0, false, false, e.date, iss);
      const auto g4 = offer_transfer_fee(x, t, c, q, x.manager_club, x.players[q].team0, false, false, x.date, iss);
      std::printf("uncapped player %u: fee 29 Aug %d, 31 Aug %d\n", q, g4 ? *g4 : -1, g5 ? *g5 : -1);
      CHECK(g4 && g5 && *g4 > 0 && *g5 == (uint32_t(int32_t(double(*g4) * 1.3)) > 99999900u ? 99999900 : int32_t(double(*g4) * 1.3)));
      // Session 108: U1 after a CPU move. A contract move with an offer value > 0 sets record +0x144 bit 30, which opens the fee cap's
      // Finance_Player_OfferValue branch; a later move with value 0 closes it again. The bit survives a session save and load.
      uint32_t to = 0xFFFFFFFFu;
      for (const Team& tm : x.teams)
        if (tm.kind == x.team_of(x.players[q].team0)->kind && tm.handle != x.players[q].team0 && tm.handle != x.manager_club && tm.roster.size() < 30) { to = tm.handle; break; }
      CHECK(to != 0xFFFFFFFFu);
      if (to != 0xFFFFFFFFu) {
        std::vector<std::string> mi;
        Move m;
        m.player = q;
        m.from = x.players[q].team0;
        m.to = to;
        m.contract_end = make_date(2024, 6, 30);
        m.wage = offer_wage(x, t.development, q, to);
        m.offer_value = offer_value(x, t, q, to);
        CHECK(*m.offer_value > 0);
        execute_moves(x, t.development.rating, {m}, mi);
        const auto cap1 = offer_fee_cap(x, t, q, to);
        CHECK(mi.empty() && has_offer_value_flag(x.players[q]) && cap1 && *cap1 == offer_value(x, t, q, to));
        const WorldSave ld = load_world(save_session(x, rng0, nullptr));
        CHECK(ld.world.players[q].f147 == x.players[q].f147 && snap(ld.world) == snap(x));
        m.to = m.from;  // back to the first club, with a contract of value 0
        m.from = to;
        m.offer_value = 0;
        execute_moves(x, t.development.rating, {m}, mi);
        const auto cap0 = offer_fee_cap(x, t, q, m.to);
        std::printf("U1 after a move: player %u to %08x, cap with value %d, cap after value 0: %d\n", q, to, cap1 ? *cap1 : -1, cap0 ? *cap0 : -1);
        CHECK(!has_offer_value_flag(x.players[q]) && cap0 && *cap0 == 0);
      }
    }
  }
  // Save / resume: after an offer, a session save loads to the same state; the next day's tracker step agrees.
  {
    World x = seeded({kDavies});
    offer(x, kCmdOfferTransfer, kDavies, kBayern);
    const WorldSave ld = load_world(save_session(x, rng0, nullptr));
    CHECK(snap(ld.world) == snap(x));
    World a = x, b = ld.world;
    DealsReport ra, rb;
    tracker_daily_step(a.deals, a.date, false, &ra);
    tracker_daily_step(b.deals, b.date, false, &rb);
    CHECK(snap(a) == snap(b) && ra.unanswered_offers == rb.unanswered_offers && ra.unanswered_offers.size() == 2);
    // date B (31 Aug) passes with no answer: the tracker's D rule closes the slot on 1 September and clears the entry (game rule, ported;
    // in the game U2's answer comes first).
    tracker_daily_step(a.deals, make_date(2022, 9, 1), false, &ra);
    CHECK(a.deals.lists[0].empty() && a.deals.offers_empty());
  }
  // Save / resume with loans (v23 layout, session 118): an enabled BuyOutOption with its held PlayerContract's id survives, and an
  // unticked loan holds none.
  {
    World x = seeded({kDavies});
    const auto r1 = loan_offer(x, kCmdOfferLoan, plain[7], x.players[plain[7]].team0, true, std::nullopt, std::nullopt);
    const auto r2 = offer(x, kCmdOfferShortLoan, plain[6], x.players[plain[6]].team0);
    CHECK(r1.result == CommandResult::Done && r2.result == CommandResult::Done && r1.contracts.size() == 2 && r2.contracts.size() == 1);
    const WorldSave ld = load_world(save_session(x, rng0, nullptr));
    CHECK(snap(ld.world) == snap(x));
    if (r1.contracts.size() == 2) {
      const Contract* a = find_contract(x.deals.station, r1.contracts[1]);
      const Contract* b = find_contract(ld.world.deals.station, r1.contracts[1]);
      CHECK(a && b && a->buyout && b->buyout && a->buyout->value == b->buyout->value && a->buyout->end == b->buyout->end &&
            a->buyout->wage == b->buyout->wage && a->buyout->offer_value == b->buyout->offer_value && b->loan_date == a->loan_date &&
            b->buyout->held == r1.contracts[0] && b->buyout->end != kDateInvalid && b->buyout->wage > 0);
    }
    if (r2.contracts.size() == 1) {
      const Contract* b = find_contract(ld.world.deals.station, r2.contracts[0]);
      CHECK(b && !b->buyout);
    }
  }

  // ---------------- The offer screen's rows (ml/offer_sheet.h) ----------------
  const auto command = [&](const World& x, int id, uint32_t p, uint32_t seller) {
    UserCommand c;
    c.id = id; c.player = p; c.player_id = x.players[p].id30; c.buyer = x.manager_club; c.seller = seller;
    return c;
  };
  // An offer sent as the screen opens is the offer without any terms.
  std::string why;
  for (const auto& [id, p] : {std::pair{kCmdOfferTransfer, kDavies}, {kCmdOfferLoan, plain[0]}, {kCmdOfferShortLoan, plain[1]}, {kCmdOfferTransfer, plain[2]}}) {
    World x = seeded({kDavies}), y = x;
    UserCommand c = command(x, id, p, x.players[p].team0);
    CHECK(run_user_command(x, t, c).result == CommandResult::Done);
    const std::optional<OfferSheet> s = open_offer(y, t, c, why);
    CHECK(s && !s->changed() && !s->later && s->loan() == (id != kCmdOfferTransfer));
    if (!s) { std::printf("  %s\n", why.c_str()); continue; }
    static_cast<OfferTerms&>(c) = offer_terms(y, t, *s);
    CHECK(run_user_command(y, t, c).result == CommandResult::Done && snap(x) == snap(y));
  }
  // A transfer: the steps of the game's table 0x1426B3000 on the amounts of the captured offer for Davies.
  {
    World x = seeded({kDavies});
    x.players[kDavies].f147 |= kF147OfferValue;   // his club asks the release fee
    UserCommand c = command(x, kCmdOfferTransfer, kDavies, kBayern);
    std::optional<OfferSheet> s = open_offer(x, t, c, why);
    CHECK(s && s->rows.size() == 9 && s->cap == 657599);
    if (s) {
      const auto at = [&](OfferItem item) { const OfferRow* r = s->row(item); return r ? r->at : -1; };
      CHECK(at(OfferItem::fee) == 5 && at(OfferItem::resale) == 0 && at(OfferItem::exchange) == 0 && at(OfferItem::wage) == 5 && at(OfferItem::years) == 0);
      CHECK(at(OfferItem::release_fee) == 6 && at(OfferItem::appearance) == 0 && at(OfferItem::win) == 0 && at(OfferItem::clean_sheet) == 0 && at(OfferItem::goal) == -1);   // a defender
      CHECK(!set_row(*s, OfferItem::fee, 12) && !set_row(*s, OfferItem::fee, 5) && set_row(*s, OfferItem::fee, 4) && s->changed());
      CHECK(offer_terms(x, t, *s).fee == 304623);        // 338,470 x 0.9
      CHECK(set_row(*s, OfferItem::fee, 11) && offer_terms(x, t, *s).fee == 657599);   // the last step: the release fee
      CHECK(set_row(*s, OfferItem::resale, 3) && set_row(*s, OfferItem::wage, 7) && set_row(*s, OfferItem::years, 2) && set_row(*s, OfferItem::release_fee, 0) && set_row(*s, OfferItem::win, 1));
      const OfferTerms o = offer_terms(x, t, *s);
      CHECK(o.resale == 15 && o.wage == 52580 && o.end == make_date(2025, 8, 31) && o.offer_value == 0);   // 43,817 x 1.2
      CHECK(o.options && (*o.options)[0] == 0 && (*o.options)[1] > 0 && (*o.options)[2] == 0 && (*o.options)[3] == 0);
      static_cast<OfferTerms&>(c) = o;
      const CommandReport sent = run_user_command(x, t, c);
      CHECK(sent.result == CommandResult::Done && sent.contracts.size() == 2);
      const Contract* tc = sent.contracts.size() == 2 ? find_contract(x.deals.station, sent.contracts[0]) : nullptr;
      const Contract* pc = tc ? find_contract(x.deals.station, sent.contracts[1]) : nullptr;
      CHECK(tc && tc->fee == 657599 && tc->resell && tc->resell->byte_c == 15);
      const auto share = view::resale_share(x, kDavies, x.manager_club);
      CHECK(share && share->club == kBayern && share->percent == 15 && !view::resale_share(x, kDavies, kBayern) && !view::resale_share(x, kDavies + 1, x.manager_club));
      CHECK(pc && pc->wage == 52580 && pc->end == make_date(2025, 8, 31) && pc->offer_value == 0 && pc->options == *o.options);
      // The next round starts from what was sent; the bonus on its own amount, at the middle step.
      const std::optional<OfferSheet> next = open_reoffer(x, t, 0, 0, why);
      CHECK(next && next->later && !next->changed() && next->row(OfferItem::resale)->at == 3 && next->row(OfferItem::win)->at == 5 && next->row(OfferItem::release_fee)->at == 0 && next->row(OfferItem::years)->at == 2);
      if (next) { const OfferTerms n = offer_terms(x, t, *next); CHECK(n.fee == 657599 && n.resale == 15 && n.wage == o.wage && n.end == o.end && *n.options == *o.options); }
      for (OfferRow& r : s->rows) undo_row(*s, r.item);
      CHECK(!s->changed());
      // A player in exchange: his value comes off the cash.
      uint32_t own = 0;
      while (x.players[own].team0 != x.manager_club) ++own;
      set_exchange(*s, own);
      CHECK(s->changed() && at(OfferItem::exchange) == 1 && offer_terms(x, t, *s).exchange == own && offer_cash(x, t, *s) == std::max(0, 338470 - record_value(x, t.development.rating, own)));
      x.finance.transfer = offer_cash(x, t, *s) - 1;
      CHECK(offer_over_budget(x, t, *s));
    }
  }
  // A loan: the price and the salary of the option move only with the option.
  {
    const World x = seeded({});
    std::optional<OfferSheet> s = open_offer(x, t, command(x, kCmdOfferLoan, plain[0], x.players[plain[0]].team0), why);
    CHECK(s && s->rows.size() == 4 && !s->draft.player && !s->row(OfferItem::loan_length));
    if (s) {
      CHECK(!set_row(*s, OfferItem::buyout_fee, 6) && offer_terms(x, t, *s).buyout == false);
      CHECK(set_row(*s, OfferItem::buyout, 1) && set_row(*s, OfferItem::buyout_fee, 6));
      const OfferTerms o = offer_terms(x, t, *s);
      CHECK(o.buyout == true && o.buyout_value == int32_t(float(s->draft.club->buyout->value) * 1.1f) && o.buyout_wage == s->draft.club->buyout->wage);
    }
  }

  std::printf(fails ? "user_offer_test: FAILED (%d)\n" : "user_offer_test: ok\n", fails);
  return fails ? 1 : 0;
}
