#include "scout/club_pass.h"
#include "ml/calendar.h"

#include <algorithm>
#include <array>
#include <stdexcept>

#include "ml/agent_queue.h"
#include "ml/career_values.h"
#include "ml/contract_offer.h"
#include "ml/career_formations.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/finance.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/squad.h"
#include "ml/user_offer.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/day_calendar.h"
#include "team/rating.h"

// Each float step rounds as the game's separate single-precision SSE instructions do.
#pragma STDC FP_CONTRACT OFF

namespace pes::scout {
namespace {

constexpr uint32_t kNoTeam = 0xFFFFFFFFu;
using ml::kDateInvalid;

// Exe tables (read 2026-11-28 from the ordinary image).
constexpr std::array<uint8_t, 10> kSellerMinStrength = {60, 60, 60, 65, 65, 70, 70, 75, 75, 80};  // DAT_1427F5A80, by seller rank byte
constexpr std::array<int32_t, 10> kFeeLimit = {40000, 40000, 40000, 40000, 120000, 360000, 600000, 840000, 1080000, 1440000};  // DAT_1427ED588
constexpr int32_t kFeeReject = 3200000;  // FUN_140F2D1D0: 0x30D400

uint32_t add_days(uint32_t d, int n) { return ml::date_from_day_number(ml::day_number(d) + n); }
bool before(uint32_t a, uint32_t b) { return ml::date_before(a, b); }

void add_issue(std::vector<std::string>& issues, const std::string& s) {
  if (std::find(issues.begin(), issues.end(), s) == issues.end()) issues.push_back(s);
}

// One deal through TransferManager_ExecuteDeal_Mode0 (ml::execute_moves). A deal must not reach here for a full squad (Pass::flush).
void execute_deal(ml::World& w, const ml::MlTables& t, const PassDeal& d, std::vector<std::string>& issues) {
  ml::Move m{d.player, d.seller, d.buyer, d.loan, d.loan_end, d.contract_end, d.wage, std::nullopt};
  if (!d.loan) m.offer_value = d.offer_value;
  ml::execute_moves(w, t.rating, {m}, issues);
}

class Pass {
 public:
  // creation: the slots as the creation fill left them; otherwise (an in-season day) the slots of today's season.
  Pass(ml::World& w, const ml::MlTables& t, ClubPassReport& rep, bool creation)
      : w_(w), t_(t), rep_(rep), cal_(w, creation, rep.issues) {
    today_ = w.date;
    const ml::Team* u = ml::detail::manager_team(w);  // EditData_FindTeamByKind(3): the manager's club, also when the CPU plays it
    user_ = u ? u->handle : kNoTeam;
    g_.resize(w.players.size());
    for (size_t i = 0; i < g_.size(); ++i) std::copy_n(w.dev[i].f.begin(), g_[i].size(), g_[i].begin());
  }

  // ComAgent_SearchPassClubs's per-entry call (pass kind 1).
  void plan_transfer(const SearchResult& e, pes::competition::Xorshift128& rng, int plan_kind = 1) {
    ++rep_.planned;
    const uint32_t p = e.player, buyer = e.club;
    const uint32_t seller = seller_of(p);
    const int prob = sale_probability(p, buyer, seller);
    uint32_t date = kDateInvalid;
    if (int(rng.below(100)) < prob) date = pick_window(p, rng);
    const uint32_t state = w_.players[p].w13c & 0xF;
    const bool transfer = ((state - 2u) & 0xFFFFFFFDu) != 0;  // state not 2 or 4
    const bool contract = ml::is_invalid_date(date);
    PassDeal d;
    d.player = p;
    d.buyer = buyer;
    d.seller = seller;
    d.plan_kind = plan_kind;
    d.transfer = transfer;
    if (transfer) d.fee = fee(p, buyer, seller, !contract);  // FUN_140F2A2B0
    if (contract) {                                           // FUN_140F2A020 (ComAgent_BuildContractOffer)
      d.contract_end = contract_length(p, buyer, rng);
      d.wage = player_wage(p, buyer);
      // payload +0x10 = Finance_Player_OfferValue(player, buyer); called again with the same arguments when the buyer's league regulation
      // is 19 or 80 (asm 0x140F2A215 / 0x140F2A24C; no state changes between the calls, no draw)
      d.offer_value = ml::offer_value(w_, t_, p, buyer);
    } else {
      d.loan = true;
      d.loan_end = date;
    }
    // Both offers are made before either is checked; either refusal cancels both.
    const bool refused_t = transfer && check(p, buyer, true, d.fee) != 0;
    const bool refused_c = contract && check(p, buyer, false, 0) != 0;
    rep_.plans.push_back({buyer, p, seller, today_, e.process, uint8_t(plan_kind), uint8_t(refused_t || refused_c), uint8_t(w_.players[p].age), uint8_t(state)});
    if (refused_t || refused_c) return;
    rep_.deals.push_back(d);
  }

  // ComAgent_FlushDeals (0x140F30BF0): every queued deal, in queue order, with agent +0xAE8 = its plan kind (the queue entry's +0x18,
  // ComAgent_PlanTransfer's kind). Each post runs synchronously to the end (probe 42 stacks: MessageQueue_Post 0x1414A03E0 dispatches
  // inside the caller): ComAgent_SendNegotiation calls the agent's slot 14 (FUN_140F2E780, ComAgentComponent vtable +0x70), which
  // re-runs ComAgent_Offer_Check on the World as the earlier deals of this flush left it; a refusal (2) ends the negotiation, otherwise
  // the deal executes before the next entry is posted. Returns the executed deals. probable (read 2026-12-05; no capture of a refusal).
  // fidelity: behavioural. The game queues the transfer and the contract offer as two entries, each re-checked; here a deal's offers
  // are re-checked together before it executes. FUN_140F2E780's later steps (FUN_140F2C3B0, FUN_140F2D830, a Below(100) draw) are
  // not ported: probe 69's flush executed every accepted deal (29 of 29) and drew nothing.
  std::vector<PassDeal> flush(const std::vector<PassDeal>& deals) {
    std::vector<PassDeal> done;
    for (const PassDeal& d : deals) {
      if (user_ != kNoTeam && (d.buyer == user_ || d.seller == user_)) { issue("a deal with the user club: MLTransfer_PostUserMove not ported"); continue; }
      pass_kind_ = d.plan_kind;
      const bool refused = (d.transfer && check(d.player, d.buyer, true, d.fee) != 0) || (!d.loan && check(d.player, d.buyer, false, 0) != 0);
      pass_kind_ = 0;
      if (refused) { ++rep_.refused; continue; }
      execute_deal(w_, t_, d, rep_.issues);
      done.push_back(d);
    }
    return done;
  }
  void execute() { rep_.deals = flush(rep_.deals); }

  void issue(const std::string& s) { add_issue(rep_.issues, s); }

 private:
  ml::World& w_;
  const ml::MlTables& t_;
  ClubPassReport& rep_;
  uint32_t today_ = kDateInvalid, user_ = kNoTeam;
  int pass_kind_ = 0;  // agent +0xAE8: 0 while planning (ComAgent_SearchPassLayers sets it), the deal's plan kind during the flush
  std::vector<std::array<int32_t, pes::team::kGetters>> g_;
  DayCalendar cal_;

  const TeamSearchFields* fields(uint32_t handle) const {
    const ml::Team* tm = w_.team_of(handle);
    return tm ? &tm->search : nullptr;
  }
  int age(uint32_t p) const { return w_.players[p].age & 0xFF; }
  int rating(uint32_t p) const { return pes::team::position_rating(g_[p], t_.rating, 0xD, 2) & 0xFF; }  // code 0xD, condition 2

  // ---- calendar queries over the day table (scout/day_calendar.h; FUN_141571AE0, FUN_14156F080 / FUN_14156F330 below) ----
  bool passed(int type, uint32_t d) const { return cal_.passed(type, d); }
  bool started(int type, uint32_t d) const { return cal_.started(type, d); }
  bool window_open(uint32_t d) const { return cal_.window_open(d); }
  uint32_t event_date(int type) {  // Date_FromMonthDay: the first day-table date of the event (month and day used)
    const std::optional<uint32_t> ev = ml::calendar_event_date(w_, type);
    if (!ev) { issue("calendar event " + std::to_string(type) + " missing: club-pass dates not valid"); return ml::make_date(2020, 1, 1); }
    return *ev;
  }
  // FUN_14156F080 (events 5 and 8) / FUN_14156F330 (events 3 and 6): scout::next_event_pair (day_calendar.h).
  uint32_t next_of(int ev_a, int ev_b, uint32_t d) { return next_event_pair(w_, ev_a, ev_b, d, rep_.issues); }

  // ---- PlanTransfer's inputs ----
  // FUN_140F2BFD0: the club an offer is made to.
  uint32_t seller_of(uint32_t p) {
    const ml::Player& pl = w_.players[p];
    if (pl.f14a & 1) return pl.loan_owner;
    const uint32_t state = pl.w13c & 0xF;
    // FUN_14151F330: state 3, or a player of the user club's reserve side, is the user club's
    bool users = state == 3;
    for (const ml::Team& tm : w_.teams)
      if (user_ != kNoTeam && tm.parent == user_ && pl.team0 == tm.handle) users = true;
    if (users) { issue("an offer for a player of the user club (FUN_14151F330): the user branch of the offer check is not ported"); return user_; }
    if (state == 4) return kNoTeam;
    return pl.team0;
  }

  // ComAgent_SaleProbability (0x140F2C110): 0, 30, 50 or 100.
  int sale_probability(uint32_t p, uint32_t buyer, uint32_t seller) {
    if (seller == kNoTeam) return 0;
    const TeamSearchFields* fb = fields(buyer);
    const TeamSearchFields* fs = fields(seller);
    if (!fb || !fs) { issue("an offer between teams without records"); return 0; }
    if (ranking_byte(w_, buyer) < ranking_byte(w_, seller)) {
      if ((fs->w63c & 0x6000000u) == 0x4000000u && age(p) < 24) return 100;
      if (w_.players[p].f14a >> 2 & 1) return 100;  // +0x148 bit 18
    }
    const uint32_t tier = fb->w63c >> 5 & 0xF;
    const bool open = window_open(today_);
    const bool e6 = open && passed(6, today_);
    if (tier > 7 && e6) return 50;
    const bool e3 = open && passed(3, today_);
    if ((tier < 8 || !e3) && (tier < 5 || !e6)) return 0;
    return 30;
  }

  // ComAgent_PickWindow (0x140F2BCE0): a loan end, one Below(100).
  uint32_t pick_window(uint32_t p, pes::competition::Xorshift128& rng) {
    const uint32_t base = next_of(5, 8, add_days(today_, -1));
    auto in_year = [&](int ev) {
      const uint32_t r = event_date(ev);
      uint32_t d = ml::make_date(ml::date_year(base), ml::date_month(r), ml::date_day(r));
      const bool earlier = ml::date_month(r) != ml::date_month(base) ? ml::date_month(r) < ml::date_month(base) : ml::date_day(r) < ml::date_day(base);
      if (earlier) d = ml::make_date(ml::date_year(base) + 1, ml::date_month(r), ml::date_day(r));
      return d;
    };
    const uint32_t w18 = in_year(0x18), w19 = in_year(0x19);
    const uint32_t c = ml::contract_date(w_.players[p]);
    const bool first19 = rng.below(100) < 50;
    for (uint32_t cand : first19 ? std::array<uint32_t, 2>{w19, w18} : std::array<uint32_t, 2>{w18, w19})
      if (before(cand, c)) return cand;
    return kDateInvalid;
  }

  // MLSetup_PlayerWage (Finance_Player_WageValue) at the buyer.
  int32_t player_wage(uint32_t p, uint32_t buyer) const { return ml::setup_player_wage(w_, t_, p, buyer); }

  // ComAgent_ContractLength (0x140F2BB30): the contract offer's end (ml::contract_offer_end).
  uint32_t contract_length(uint32_t p, uint32_t buyer, pes::competition::Xorshift128& rng) {
    const auto d = ml::contract_offer_end(w_, t_, p, buyer, today_, rng);
    if (!d) { issue("calendar event 5 or 8, or the season month, missing: contract offer end not valid"); return ml::make_date(2020, 1, 1); }
    if (buyer == user_) issue("a contract offer from the user club: ContractLength's user rule (event 8) not applied");
    return *d;
  }

  // ---- the fee (FUN_140EEC060 with the transfer-offer flag) ----
  // ComAgent_PlanFlagsOfPlayer (FUN_140EE1AC0) on the seller's plan: the player's entry, else FUN_140F5D270's flags (plan_flags_of).
  uint32_t plan_flags(uint32_t seller, uint32_t p) {
    const ml::Team* tm = w_.team_of(seller);
    if (!tm) return 0;
    return plan_flags_of(w_, t_, agent_club_plan(w_, t_, size_t(tm - w_.teams.data())), p) & 0xFF;
  }
  int32_t fee(uint32_t p, uint32_t buyer, uint32_t seller, bool loan) {
    if (buyer == kNoTeam || seller == kNoTeam) return 0;
    return ml::transfer_offer_fee(w_, t_, cal_, p, buyer, seller, loan, true, today_, [&] { return plan_flags(seller, p); }, rep_.issues);
  }

  // ---- the offer check (FUN_140F2C750), game kind 9 with neither side the user club ----
  // FUN_140EE8380 through FUN_140EE2AA0 for a CPU club: the squad, less its loaned-in players (d < 0) or plus its loaned-out ones (d > 0).
  bool squad_ok(uint32_t handle, int d) const { return ml::squad_change_allowed(w_, w_.team_of(handle), d); }
  bool blocked(uint32_t p) const { return player_unsignable(w_.players[p]); }  // FUN_140F2D520
  int check(uint32_t p, uint32_t buyer, bool transfer, int32_t fee) {
    const uint32_t seller = seller_of(p);
    if (user_ != kNoTeam && (buyer == user_ || seller == user_)) { issue("an offer the user club is party to: FUN_140F2C750's user branch not ported"); return 1; }
    // FUN_140F2CFA0 (FUN_140EE9BB0 reads the user club's tracker lists, empty at creation)
    const uint32_t state = w_.players[p].w13c & 0xF;
    if (!squad_ok(buyer, 1) || (state != 3 && !squad_ok(seller, -1)) || blocked(p)) return 1;
    if (pass_kind_ == 1 || pass_kind_ == 2) return 0;  // agent +0xAE8 - 1 < 2 (only during the flush): accepted here
    if (seller == kNoTeam) return 0;
    const ml::Team* s = w_.team_of(seller);
    if (!s) return 0;
    std::vector<uint8_t> ratings;
    for (uint32_t x : s->roster) if (x != p) ratings.push_back(uint8_t(rating(x)));
    if (pes::team::team_rating(ratings) < kSellerMinStrength[size_t(std::clamp(ranking_byte(w_, seller), 0, 9))]) return 1;
    if (s->roster.size() < 20) return 1;
    if (!transfer) return 0;
    // FUN_140F2D1D0
    const TeamSearchFields* fb = fields(buyer);
    const TeamSearchFields* fs = fields(seller);
    for (size_t k = 0; k < 3 && fb && fs; ++k)
      if (fb->related[k] == seller || fs->related[k] == buyer) return 1;
    if (fee > kFeeReject) return 1;
    const int32_t limit = !fb || fb->w648 == 0 ? kFeeLimit[size_t(std::clamp(ranking_byte(w_, buyer), 0, 9))]
                                               : int32_t(float(fb->w648) * 1.1f);
    return fee <= limit ? 0 : 1;
  }
};

}  // namespace

int creation_window_status(const ml::World& w, std::vector<std::string>* issues) {
  if (w.calendar.size() != ml::kCalendarRows) { if (issues) issues->push_back("window status: the World holds no calendar"); return 0; }
  return ml::event_day_status(w, w.date, w.duty_from, w.august_start);
}

ClubPassReport run_creation_club_pass(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
  ClubPassReport rep;
  rep.window_status = creation_window_status(w, &rep.issues);
  if (rep.window_status != 2) return rep;
  rep.ran = true;
  Pass pass(w, t, rep, true);
  rep.searches = search_pass_clubs(w, t, rng, [&](const ClubSearch& cs, pes::competition::Xorshift128& g) {
    for (const SearchResult& e : cs.results) pass.plan_transfer(e, g);
  });
  pass.execute();
  return rep;
}

ClubPassReport run_daily_club_pass(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
  ClubPassReport rep;
  rep.ran = true;
  Pass pass(w, t, rep, false);
  Searcher search(w, t, rng);  // the agent's persistent index (World::agents.index)
  rep.searches = search.club_pass([&](const ClubSearch& cs, pes::competition::Xorshift128& g) {
    for (const SearchResult& e : cs.results) pass.plan_transfer(e, g);
  });
  for (const std::string& s : search.issues()) pass.issue(s);
  return rep;
}

ClubPassReport flush_deals(ml::World& w, const ml::MlTables& t, const std::vector<PassDeal>& deals) {
  ClubPassReport rep;
  rep.ran = true;
  Pass pass(w, t, rep, false);
  rep.deals = pass.flush(deals);
  return rep;
}

ClubPassReport run_layer_pass(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng,
                              std::array<SearchLayer, 4>& layers, uint8_t difficulty, const std::vector<uint32_t>& used,
                              const LayerPassHooks& hooks) {
  ClubPassReport rep;
  rep.ran = true;
  Pass pass(w, t, rep, false);
  Searcher search(w, t, rng);
  search.prepare();
  for (uint32_t p : used) search.mark_used(p);
  for (SearchLayer& layer : layers) {
    const ClubBatch batch = next_club_batch(layer, t.search, difficulty, rng);
    const int plan_kind = batch.set == 1 ? 2 : batch.set == 2 ? 1 : 0;
    for (uint32_t club : batch.clubs) {
      const LayerClubEvent ev{layer.layer, batch.set, club};
      if (hooks.before) hooks.before(ev, rng);
      ClubSearch cs = search.layer_club(club, batch.set);
      for (const SearchResult& e : cs.results) pass.plan_transfer(e, rng, plan_kind);
      if (hooks.after) hooks.after(ev, cs.results, rng);
      if (!cs.results.empty()) rep.searches.push_back(std::move(cs));
    }
  }
  for (const std::string& s : search.issues()) pass.issue(s);
  return rep;
}

namespace {

// A user-club match dated `date` and not yet played (FUN_14151CC70, the first part of Calendar_TransferWindowStatus 0x14150D990): status 2.
bool user_plays_on(const ml::World& w, uint32_t date) {
  return std::any_of(w.matches.begin(), w.matches.end(), [&](const ml::Match& m) {
    if (m.date != date || m.played) return false;
    const ml::Team *h = w.team_of(m.home), *a = w.team_of(m.away);
    return h && a && (h->user || a->user);
  });
}

// One club search whose plans join `rep`; returns the accepted deals, still to be queued.
std::vector<PassDeal> search_clubs(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng, AgentDayReport& rep) {
  ClubPassReport c = run_daily_club_pass(w, t, rng);
  rep.planned += c.planned;
  rep.plans.insert(rep.plans.end(), c.plans.begin(), c.plans.end());
  for (const std::string& s : c.issues) add_issue(rep.issues, s);
  return std::move(c.deals);
}

// ComAgent_DailyClubPass 0x140F2EAF0 on `date`: `queued` joins the agent's queue after whatever the player-event generator queued earlier in
// the agents' block (A7 I2b) and one shared flush drains it (ml/agent_queue.h). On a day of window status 2 the clubs still short of players
// then search once more on the squads the flush left, and a second flush follows (exact on probe 48's 1 July 2022 log).
void daily_club_pass_component(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng, uint32_t date, bool status_2,
                               std::vector<PassDeal> queued, AgentDayReport& rep) {
  const auto flush = [&] {
    for (const PassDeal& d : queued) ml::queue_deal(w, d);
    ml::FlushReport f = ml::flush_agent_deals(w, t, date, &rng, nullptr);
    rep.refused += f.refused;
    rep.posted_incoming += f.posted_incoming;
    for (const PassDeal& d : f.executed) rep.plans.push_back({d.buyer, d.player, d.seller, date, 0, uint8_t(d.plan_kind), 2, uint8_t(w.players[d.player].age), 0xFF});
    for (const std::string& s : f.issues) add_issue(rep.issues, s);
    rep.deals.insert(rep.deals.end(), std::make_move_iterator(f.executed.begin()), std::make_move_iterator(f.executed.end()));
  };
  flush();
  if (!status_2) return;
  const size_t before = rep.planned;
  queued = search_clubs(w, t, rng, rep);
  rep.second_pass = true;
  rep.second_planned = rep.planned - before;
  flush();
}

}  // namespace

AgentDayReport run_agents_driver_step(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng) {
  AgentDayReport rep;
  const uint32_t today = w.date;
  const bool gate = transfer_window_date(today) && ml::first_window_open(w, today).value_or(false);
  const bool window_end = ml::calendar_has_event(w, 5, today) || ml::calendar_has_event(w, 8, today);
  std::vector<PassDeal> queued;
  rep.ran = true;
  if (gate || window_end) queued = search_clubs(w, t, rng, rep);
  daily_club_pass_component(w, t, rng, today, ml::event_day_status(w, today, today, w.august_start) == 2, std::move(queued), rep);
  return rep;
}

AgentDayReport run_agents_day(ml::World& w, const ml::MlTables& t, pes::competition::Xorshift128& rng, uint32_t date) {
  AgentDayReport rep;
  if (!transfer_window_date(date)) return rep;
  // ComAgent_DailyWorkGate's first-window branch (+0x1789488 clear: no ComAgent_DailyWork 0x140F2E190 until the first window's end). The flush
  // and the club pass of a status-2 day (ComAgent_DailyClubPass) are not behind the gate.
  const std::optional<bool> open = ml::first_window_open(w, date);
  if (!open) {
    add_issue(rep.issues, "agents day: +0x1789488 clear and events 5 / 8 missing (Calendar_NextContractWindowEnd); no agent work");
    return rep;
  }
  rep.ran = true;
  const uint32_t saved_date = w.date;
  const int saved_day = w.day;
  w.date = date;
  w.day = ml::day_of_year(date);
  if (*open && !w.agents.layers_built) {
    // shortcut: the game builds the layers at the setup (construct_world does) and saves them; a World loaded from a dump has none, so they are built
    // here at first use from today's World. Upgrade when a capture of the agent's layer objects at the run's start exists.
    w.agents.layers = build_search_layers(w, t.search, rng);
    w.agents.layers_built = true;
    add_issue(rep.issues, "search layers built at the first window day, not at the setup (World loaded from a dump)");
  }
  rep.club_pass = *open && (ml::calendar_has_event(w, 3, date) || ml::calendar_has_event(w, 6, date));
  if (rep.club_pass) {
    // PlayerSearch_Index_RebuildStep: the index is rebuilt only here (1 January / 1 July, before the winter youth path and the summer
    // regens), so records reset afterwards stay in their old players' buckets until the next one (FINDINGS session 88).
    Searcher(w, t, rng).rebuild_index();
    ClubPassReport c = run_daily_club_pass(w, t, rng);
    rep.planned += c.planned;
    rep.plans = std::move(c.plans);
    rep.deals = std::move(c.deals);
    for (const std::string& s : c.issues) add_issue(rep.issues, s);
  }
  if (*open) {
    ClubPassReport l = run_layer_pass(w, t, rng, w.agents.layers, w.agents.difficulty, {});  // the club pass marked its players in the index
    rep.planned += l.planned;
    rep.plans.insert(rep.plans.end(), l.plans.begin(), l.plans.end());
    rep.deals.insert(rep.deals.end(), l.deals.begin(), l.deals.end());
    for (const std::string& s : l.issues) add_issue(rep.issues, s);
  }
  // Then ComAgent_DailyClubPass. Its status 2: 1 July and 1 January, the days the game stops for the user in the window, and a day the user's
  // club plays.
  std::vector<PassDeal> queued = std::move(rep.deals);
  rep.deals.clear();
  daily_club_pass_component(w, t, rng, date, user_plays_on(w, date) || ml::event_day_status(w, date, w.duty_from, w.august_start) == 2, std::move(queued), rep);
  w.date = saved_date;
  w.day = saved_day;
  return rep;
}

}  // namespace pes::scout
