#include "audit_script.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "ml/date.h"
#include "ml/ml_day.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_tracker.h"
#include "scout/day_calendar.h"

using namespace pes::ml;

namespace ia2 {

namespace {

constexpr uint32_t kMsgUserMoveRecorded = 0x10C0015;  // MLTransfer_PostUserMove, posted per executed move of the user club (user_commands.cpp)
constexpr int kMinSeniorAge = 20;                      // "senior" of the purchases rule (spec section 2): age 20 or more
constexpr int64_t kWeekDays = 7;
constexpr int64_t kBuyOutDelayDays = 30;  // loans: exercise a loaned-in player's buy-out 30 days after his arrival (spec section 2); loan_buy: bid for him

using Key = std::pair<uint16_t, uint32_t>;  // contract id, serial

// The last-round contract of each negotiation of a slot; false when the slot is not readable (no rounds or a dead contract).
bool lasts_of(const World& w, const TrackerSlot& slot, std::vector<const Contract*>& lasts, bool& waiting, int& user_rounds, int kind_user) {
  lasts.clear();
  waiting = false;
  user_rounds = 0;
  if (slot.negotiations.empty()) return false;
  for (const Negotiation& n : slot.negotiations) {
    if (n.rounds.empty()) return false;
    const Contract* c = find_contract(w.deals.station, n.rounds.back().contract);
    if (!c) return false;
    lasts.push_back(c);
    waiting = waiting || n.rounds.back().kind == kind_user;
    user_rounds = std::max<int>(user_rounds, int(std::count_if(n.rounds.begin(), n.rounds.end(), [&](const Round& r) { return r.kind == kind_user; })));
  }
  return true;
}

// The offer command of this window week: purchases -> transfer; loans -> loan / short loan alternating; mixed -> transfer on even weeks,
// a loan on odd ones; loan_buy -> loan / short loan alternating (its transfer offers are plan_loan_purchase's).
// PES_IA2_RETRY=1 (diagnostic): retry failed re-offers and exercises every day, as IA2a did.
bool skip_failed(const ScriptState& st, const Action& a) {
  static const bool retry = std::getenv("PES_IA2_RETRY") != nullptr;
  return !retry && st.failed.count({int(a.kind), a.key}) != 0;
}

int offer_command(Scenario sc, const ScriptState& st, int64_t week) {
  const int loan = st.loan_offers % 2 == 0 ? kCmdOfferLoan : kCmdOfferShortLoan;
  if (sc == Scenario::Loans || sc == Scenario::LoanBuy) return loan;
  if (sc == Scenario::Mixed && week % 2 == 1) return loan;
  return kCmdOfferTransfer;
}

// loan_buy: a transfer offer to the owner of a player the user club holds on loan, 30 days after the loan's activation date, once per loan.
// The agreed purchase then meets the registered loan contract (PostDeal_B's v105 route).
bool plan_loan_purchase(const World& w, const MlTables& t, const pes::scout::DayCalendar& cal, const ScriptState& st, const std::set<uint32_t>& open_clubs,
                        std::vector<std::string>& issues, std::vector<Action>& out) {
  for (const ContractRef& r : w.deals.loaned_in) {
    const Contract* c = find_contract(w.deals.station, r.id);
    if (!c || c->serial != r.serial || is_invalid_date(c->status_date) || !on_loan(w.players[c->player]) || open_clubs.count(uint32_t(c->subject))) continue;
    if (day_number(w.date) - day_number(c->status_date) < kBuyOutDelayDays) continue;
    Action a;
    a.kind = Action::Kind::Offer;
    a.cmd = kCmdOfferTransfer;
    a.player = c->player;
    a.seller = uint32_t(c->subject);
    a.key = {c->id, c->serial};
    if (st.failed.count({int(a.kind), a.key})) continue;
    const std::optional<int32_t> fee = offer_transfer_fee(w, t, cal, a.player, w.manager_club, a.seller, false, false, w.date, issues);
    if (!fee || *fee <= 0 || *fee > w.finance.transfer) continue;
    out.push_back(a);
    return true;
  }
  return false;
}

void plan_purchases(const World& w, const MlTables& t, Scenario sc, const ScriptState& st, std::vector<Action>& out) {
  std::set<uint32_t> open_clubs;  // sellers with a negotiation still open (status 1, 3 or 4)
  const Team* user = w.team_of(w.manager_club);
  if (!user) return;
  for (size_t i = 0; i < w.deals.lists[0].size(); ++i) {
    std::vector<const Contract*> lasts;
    bool waiting;
    int user_rounds;
    if (!lasts_of(w, w.deals.lists[0][i], lasts, waiting, user_rounds, 1)) continue;
    const bool all3 = std::all_of(lasts.begin(), lasts.end(), [](const Contract* c) { return c->status == 3; });
    const bool counter = !waiting && std::all_of(lasts.begin(), lasts.end(), [](const Contract* c) { return c->status == 1 || c->status == 3; }) &&
                         std::any_of(lasts.begin(), lasts.end(), [](const Contract* c) { return c->status == 1; });
    for (const Contract* c : lasts)
      if (c->kind == kContractTeam && (c->status == 1 || c->status == 3 || c->status == 4)) open_clubs.insert(uint32_t(c->subject));
    // An agreed slot (a transfer: PlayerContract + TeamContract; a loan: the TeamContract alone, or with its held buy-out contract).
    const bool agreed = !waiting && all3 && std::any_of(lasts.begin(), lasts.end(), [](const Contract* c) { return c->kind == kContractTeam; });
    if (agreed) {
      Action a;  // the UI pre-check runs in apply(), against the World as the earlier actions of the step left it
      a.kind = Action::Kind::AcceptPurchase;
      a.slot = i;
      a.contract_a = lasts[0]->id;
      a.contract_b = lasts.size() > 1 ? lasts[1]->id : kNoContract;
      a.key = {lasts[0]->id, lasts[0]->serial};
      if (skip_failed(st, a)) continue;
      out.push_back(a);
    } else if (counter && user_rounds == 1) {  // one re-offer at the counter's terms; a second counter: nothing
      Action a;
      a.kind = Action::Kind::Reoffer;
      a.list = 0;
      a.slot = i;
      a.key = {lasts[0]->id, lasts[0]->serial};
      if (skip_failed(st, a)) continue;
      out.push_back(a);
    }
  }
  std::vector<std::string> issues;
  pes::scout::DayCalendar cal(w, false, issues);
  const int64_t week = day_number(w.date) / kWeekDays;
  if (week == st.last_offer_week || !cal.window_open(w.date) || !w.finance.loaded) return;
  if (sc == Scenario::LoanBuy && plan_loan_purchase(w, t, cal, st, open_clubs, issues, out)) return;
  const int cmd = offer_command(sc, st, week);
  std::vector<uint32_t> clubs;
  for (const World::LeagueKey& lk : w.league_keys)
    if (std::find(lk.teams.begin(), lk.teams.end(), w.manager_club) != lk.teams.end()) { clubs = lk.teams; break; }
  std::sort(clubs.begin(), clubs.end());
  for (uint32_t club : clubs) {
    const Team* tm = w.team_of(club);
    if (club == w.manager_club || !tm || tm->user || !is_club_team(*tm) || open_clubs.count(club)) continue;
    std::optional<uint32_t> best;
    int32_t best_fee = 0;
    for (uint32_t idx : tm->roster) {
      const Player& pl = w.players[idx];
      if (pl.id30 == 0 || on_loan(pl) || pl.age < kMinSeniorAge) continue;
      if (offer_precheck(w, t, cmd, idx, {}).kind != PrecheckResult::Kind::Allowed) continue;  // the UI would refuse to start it
      const std::optional<int32_t> fee = offer_transfer_fee(w, t, cal, idx, w.manager_club, club, false, false, w.date, issues);
      if (!fee || *fee <= 0 || *fee > w.finance.transfer) continue;
      if (!best || *fee < best_fee || (*fee == best_fee && idx < *best)) { best = idx; best_fee = *fee; }
    }
    if (!best) continue;
    Action a;
    a.kind = Action::Kind::Offer;
    a.cmd = cmd;
    a.buyout = sc != Scenario::LoanBuy && cmd != kCmdOfferTransfer && st.loan_offers / 2 % 2 == 1;  // every other pair of loans carries the buy-out
    a.player = *best;
    a.seller = club;
    out.push_back(a);
    return;
  }
}

// loans / mixed: exercise the buy-out of a loaned-in player whose loan TeamContract holds a buy-out option not yet exercised, 30 days
// after the loan's activation date.
void plan_buyouts(const World& w, const ScriptState& st, std::vector<Action>& out) {
  for (const ContractRef& r : w.deals.loaned_in) {
    const Contract* c = find_contract(w.deals.station, r.id);
    if (!c || c->serial != r.serial || !c->buyout || c->buyout->byte_10 != 0 || is_invalid_date(c->status_date)) continue;
    if (day_number(w.date) - day_number(c->status_date) < kBuyOutDelayDays) continue;
    Action a;
    a.kind = Action::Kind::ExerciseBuyOut;
    a.contract_a = c->id;
    a.key = {c->id, c->serial};
    if (skip_failed(st, a)) continue;
    out.push_back(a);
  }
}

// Incoming offers (list 1). incoming_counter: re-offer (first at fee x 5 / 4). boundary: accept the first one, once. mixed: by the
// slot's TeamContract id: id % 4 == 3 accept, even re-offer, odd let it lapse.
void plan_incoming(const World& w, Scenario sc, const ScriptState& st, std::vector<Action>& out) {
  for (size_t i = 0; i < w.deals.lists[1].size(); ++i) {
    std::vector<const Contract*> lasts;
    bool waiting;
    int k;  // the user's re-offers so far (kind-2 rounds)
    if (!lasts_of(w, w.deals.lists[1][i], lasts, waiting, k, 2) || waiting) continue;
    if (!std::all_of(lasts.begin(), lasts.end(), [](const Contract* c) { return c->status == 1; })) continue;  // agreed, refused or closed: nothing
    const Contract* tc = nullptr;
    for (const Contract* c : lasts)
      if (c->kind == kContractTeam) tc = c;
    bool accept = false;
    if (sc == Scenario::Boundary) accept = !st.boundary_done && k == 0;
    if (sc == Scenario::Mixed) {
      if (!tc) continue;
      accept = tc->id % 4 == 3 && k == 0;
      if (!accept && tc->id % 2 == 1) continue;  // odd ids: no action, the offer lapses
    }
    if (accept) {
      Action a;
      a.kind = Action::Kind::AcceptOffer;
      a.slot = i;
      a.contract_a = lasts[0]->id;
      a.contract_b = lasts.size() > 1 ? lasts[1]->id : kNoContract;
      out.push_back(a);
      if (sc == Scenario::Boundary) return;
      continue;
    }
    if (sc == Scenario::Boundary || k >= 3) continue;
    Action a;
    a.kind = Action::Kind::Reoffer;
    a.list = 1;
    a.slot = i;
    if (k == 0 && tc) a.fee = int32_t(int64_t(tc->fee) * 5 / 4);  // later re-offers take the CPU's counter as it stands
    a.key = {lasts[0]->id, lasts[0]->serial};
    if (skip_failed(st, a)) continue;
    out.push_back(a);
  }
}

const char* result_name(int i) { return i == 0 ? "done" : i == 1 ? "invalid" : "unsupported"; }

}  // namespace

std::optional<Scenario> parse_scenario(const std::string& name) {
  if (name == "none") return Scenario::None;
  if (name == "renewals") return Scenario::Renewals;
  if (name == "purchases") return Scenario::Purchases;
  if (name == "incoming_counter") return Scenario::IncomingCounter;
  if (name == "loans") return Scenario::Loans;
  if (name == "incoming_refuse") return Scenario::IncomingRefuse;
  if (name == "boundary") return Scenario::Boundary;
  if (name == "mixed") return Scenario::Mixed;
  if (name == "loan_buy") return Scenario::LoanBuy;
  return std::nullopt;
}

const char* scenario_name(Scenario s) {
  switch (s) {
    case Scenario::None: return "none";
    case Scenario::Renewals: return "renewals";
    case Scenario::Purchases: return "purchases";
    case Scenario::IncomingCounter: return "incoming_counter";
    case Scenario::Loans: return "loans";
    case Scenario::IncomingRefuse: return "incoming_refuse";
    case Scenario::Boundary: return "boundary";
    case Scenario::Mixed: return "mixed";
    case Scenario::LoanBuy: return "loan_buy";
  }
  return "?";
}

std::vector<Action> plan(const World& w, const MlTables& t, Scenario s, const ScriptState& st) {
  std::vector<Action> out;
  if (w.manager_club == 0xFFFFFFFFu) return out;
  if (s == Scenario::Purchases || s == Scenario::Loans || s == Scenario::Mixed || s == Scenario::LoanBuy) plan_purchases(w, t, s, st, out);
  if (s == Scenario::Loans || s == Scenario::Mixed) plan_buyouts(w, st, out);
  if (s == Scenario::IncomingCounter || s == Scenario::Boundary || s == Scenario::Mixed) plan_incoming(w, s, st, out);
  // incoming_refuse: no action; the offers lapse (the ported dispatcher has no decline command). renewals: automatic only.
  return out;
}

ScriptWatch::ScriptWatch() {
  for (const char* k : {"transfer", "loan", "short_loan", "reoffer0", "reoffer1", "accept_purchase", "accept_offer", "exercise_buyout"})
    for (const char* r : {"attempted", "done", "invalid", "unsupported", "precheck_refused", "precheck_unsupported"})
      counts.n[std::string("cmd.") + k + "." + r];
  for (const char* k : {"cpu.accept", "cpu.refuse", "cpu.counter", "rounds3.list0", "rounds3.list1", "vanished.list0", "vanished.list1", "expired.list0",
                        "expired.list1", "user_moves.executed", "renewals.a", "renewals.b", "renewals.accepted", "released.contracts"})
    counts.n[k];
}

void ScriptWatch::sync(const World& w, const std::vector<std::string>* texts) {
  if (!counts.after && w.deals.first_unsupported.set()) {
    counts.after = true;
    // The step's unsupported list always carries the player-event notes; those do not name the boundary, so they are left out.
    std::string joined;
    if (texts)
      for (const std::string& x : *texts)
        if (x.rfind("player events:", 0) != 0 && joined.size() < 600) joined += (joined.empty() ? "" : " | ") + x;
    counts.boundary_text = joined.empty() ? "(no issue text reported besides the player-event notes)" : joined;
  }
}

void ScriptWatch::note_deals(const DealsReport& d) {
  for (const DealsReport::Answer& a : d.answers) counts.add(a.outcome == 3 ? "cpu.accept" : a.outcome == 2 ? "cpu.refuse" : "cpu.counter");
  for (const auto& m : d.station_messages)
    if (m.first == kMsgUserMoveRecorded) counts.add("user_moves.executed");
}

void ScriptWatch::scan(const World& w) {
  std::map<std::pair<int, Key>, bool> cur;
  for (int list = 0; list < 2; ++list)
    for (const TrackerSlot& slot : w.deals.lists[size_t(list)]) {
      if (slot.negotiations.empty()) continue;
      for (const Negotiation& n : slot.negotiations) {
        const Contract* id = negotiation_identity(w.deals.station, n);
        if (id && n.rounds.size() >= 3 && long_.insert({id->id, id->serial}).second) counts.add("rounds3.list" + std::to_string(list));
      }
      const Contract* id = negotiation_identity(w.deals.station, slot.negotiations[0]);
      if (!id) continue;
      bool agreed = false;
      for (const Negotiation& n : slot.negotiations)
        if (!n.rounds.empty())
          if (const Contract* c = find_contract(w.deals.station, n.rounds.back().contract); c && c->status >= 3 && c->status <= 5) agreed = true;
      cur[{list, {id->id, id->serial}}] = agreed;
    }
  for (const auto& [key, agreed] : slots_)
    if (!cur.count(key)) {
      counts.add("vanished.list" + std::to_string(key.first));
      if (!agreed) counts.add("expired.list" + std::to_string(key.first));  // gone while still open or refused: lapsed
    }
  slots_ = std::move(cur);
}

void ScriptWatch::observe(const World& w, const DayReport* day) {
  if (day) {
    note_deals(day->deals);
    for (const auto& rc : day->deals.renewal_counts) { counts.add("renewals.a", size_t(rc[0])); counts.add("renewals.b", size_t(rc[1])); }
    counts.add("renewals.accepted", day->deals.renewals_accepted.size());
    counts.add("released.contracts", day->contracts_released);
  }
  scan(w);
  sync(w, day ? &day->unsupported : nullptr);
}

// PES_IA2_TRACE=1 (diagnostic): when a re-offer's round deadline finds no status-2 day, print the day, the August-start flag and what the
// 366-day walk saw: the user club's unplayed matches ahead and the event days that are status 2 before the August-start demotion.
void trace_deadline(const World& w, const std::vector<std::string>& issues) {
  static const bool on = std::getenv("PES_IA2_TRACE") != nullptr;
  if (!on || std::none_of(issues.begin(), issues.end(), [](const std::string& s) { return s.find("no transfer-window status-2") != std::string::npos; }))
    return;
  auto ymd = [](uint32_t d) { char b[16]; std::snprintf(b, sizeof b, "%04u-%02u-%02u", d & 0xFFFF, d >> 16 & 0xFF, d >> 24); return std::string(b); };
  int user_ahead = 0, user_any = 0;
  uint32_t first_ahead = 0;
  for (const Match& m : w.matches) {
    const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
    if (!(h && a && (h->user || a->user))) continue;
    ++user_any;
    if (m.played || day_number(m.date) < day_number(w.date)) continue;
    if (!user_ahead++ || day_number(m.date) < day_number(first_ahead)) first_ahead = m.date;
  }
  int ev2_raw = 0, ev2 = 0;
  std::string first_raw;
  for (int k = 3; k <= 3 + 366; ++k) {
    const uint32_t d = date_from_day_number(day_number(w.date) + k);
    const int raw = event_day_status(w, d, w.duty_from, false);
    const int real = event_day_status(w, d, w.duty_from, w.august_start);
    if (raw == 2 && !ev2_raw++) first_raw = ymd(d);
    if (real == 2) ++ev2;
  }
  std::printf("IA2 trace deadline %s august_start=%d duty_from=%s user_matches=%d unplayed_ahead=%d first_ahead=%s event2_days(no aug)=%d first=%s "
              "event2_days(real)=%d\n",
              ymd(w.date).c_str(), int(w.august_start), w.duty_from ? ymd(w.duty_from).c_str() : "0", user_any, user_ahead,
              user_ahead ? ymd(first_ahead).c_str() : "-", ev2_raw, first_raw.empty() ? "-" : first_raw.c_str(), ev2);
}

// A new offer without the menus' own rule (not_offered): a few of the scripted manager's offers in every run are ones the original would not hold, such as for a
// player who has only just moved, and the references contain them. shortcut: he follows the rule with the next approved change of the references (S2-P1 in
// docs/s1b-obligations.md).
ValidatedCommand offer_past_the_menus(World& w, const MlTables& t, const UserCommand& c, DealsReport* r, pes::competition::Xorshift128* rng) {
  ValidatedCommand v;
  v.player = c.player;
  v.precheck = offer_precheck(w, t, c.id, c.player, {});
  if (v.precheck.kind == PrecheckResult::Kind::Code) v.kind = ValidatedCommand::Kind::Rejected;
  if (v.precheck.kind != PrecheckResult::Kind::Allowed) return v;
  v.kind = ValidatedCommand::Kind::Validated;
  v.report = run_user_command(w, t, c, r, rng);
  return v;
}

const char* offer_kind(int cmd) { return cmd == kCmdOfferLoan ? "loan" : cmd == kCmdOfferShortLoan ? "short_loan" : "transfer"; }

void apply(World& w, const MlTables& t, pes::competition::Xorshift128& gen, const std::vector<Action>& acts, ScriptState& st, ScriptWatch& watch) {
  for (const Action& a : acts) {
    DealsReport dr;
    std::string kind;
    int res = 1;
    std::vector<std::string> issues;
    if (a.kind == Action::Kind::Reoffer) {
      kind = a.list == 0 ? "reoffer0" : "reoffer1";
      ReOffer ro;
      ro.list = a.list;
      ro.slot = a.slot;
      ro.fee = a.fee;
      const OfferReport rep = run_user_reoffer(w, t, ro, &dr, &gen);
      res = int(rep.result);
      issues = rep.issues;
      trace_deadline(w, issues);
    } else {
      UserCommand c;
      if (a.kind == Action::Kind::Offer) {
        kind = offer_kind(a.cmd);
        c.id = a.cmd;
        c.player = a.player;
        c.player_id = w.players[a.player].id30;
        c.buyer = w.manager_club;
        c.seller = a.seller;
        c.buyout = a.buyout;
        st.last_offer_week = day_number(w.date) / kWeekDays;  // the week is used up whatever the result
        if (a.cmd != kCmdOfferTransfer) ++st.loan_offers;
        if (a.key.first != kNoContract) st.failed.insert({int(a.kind), a.key});  // one bid per loan, whatever the result
      } else if (a.kind == Action::Kind::AcceptPurchase) {
        kind = "accept_purchase";
        c.id = kCmdAcceptPurchase;
        c.contract_a = a.contract_a;
        c.contract_b = a.contract_b;
        c.slot = uint32_t(a.slot);
      } else if (a.kind == Action::Kind::ExerciseBuyOut) {
        kind = "exercise_buyout";
        c.id = kCmdExerciseBuyOut;
        c.contract_a = a.contract_a;
      } else {
        kind = "accept_offer";
        c.id = kCmdAcceptOffer;
        c.contract_a = a.contract_a;
        c.contract_b = a.contract_b;
        st.boundary_done = true;
      }
      // The UI's order (run_validated_command, UP2): the pre-check with the UI's arguments, then the unchanged dispatcher. A refusal (a
      // message code) or an uncovered branch (Unsupported) means the user cannot start it: nothing runs.
      watch.counts.add("cmd." + kind + ".attempted");
      const ValidatedCommand vc = a.kind == Action::Kind::Offer ? offer_past_the_menus(w, t, c, &dr, &gen) : run_validated_command(w, t, c, &dr, &gen);
      const PrecheckResult& pre = vc.precheck;
      if (vc.kind == ValidatedCommand::Kind::Rejected) {
        watch.counts.add("cmd." + kind + ".precheck_refused");
        watch.counts.add("precheck." + kind + (pre.kind == PrecheckResult::Kind::NotOffered ? ".not_offered" : ".code" + std::to_string(pre.code)));
        continue;
      }
      if (vc.kind == ValidatedCommand::Kind::Unsupported) {
        watch.counts.add("cmd." + kind + ".precheck_unsupported");
        watch.counts.issues[kind + ".precheck_unsupported: " + pre.reason]++;
        continue;
      }
      const CommandReport& rep = vc.report;
      res = rep.result == CommandResult::Done ? 0 : rep.result == CommandResult::Invalid ? 1 : 2;
      issues = rep.issues;
      watch.counts.add("cmd." + kind + "." + result_name(res));
      if (res != 0 && a.key.first != kNoContract) st.failed.insert({int(a.kind), a.key});
      if (res != 0 && !issues.empty()) {
        watch.counts.reasons.emplace(kind + "." + result_name(res), issues.back());
        for (const std::string& x : issues) watch.counts.issues[kind + "." + result_name(res) + ": " + x]++;
      }
      if (a.kind == Action::Kind::AcceptPurchase &&  // the purchase of a player whose loan contract is registered
          std::any_of(dr.station_messages.begin(), dr.station_messages.end(), [](const auto& m) { return m.first == kMsgDealList1; }))
        watch.counts.add("accept_purchase.registered_loan");
      watch.note_deals(dr);
      watch.sync(w, &issues);
      continue;
    }
    // OfferReport::Result is Done, Invalid, Unsupported in that order too.
    watch.counts.add("cmd." + kind + ".attempted");
    watch.counts.add("cmd." + kind + "." + result_name(res));
    if (res != 0 && a.key.first != kNoContract) st.failed.insert({int(a.kind), a.key});
    if (res != 0 && !issues.empty()) {
      watch.counts.reasons.emplace(kind + "." + result_name(res), issues.back());
      for (const std::string& x : issues) watch.counts.issues[kind + "." + result_name(res) + ": " + x]++;
    }
    watch.note_deals(dr);
    watch.sync(w, &issues);
  }
}

void StatusWatch::check(const World& w) {
  std::map<Key, uint8_t> cur;
  for (const Contract& c : w.deals.station.contracts) {
    const Key k{c.id, c.serial};
    cur[k] = c.status;
    const auto p = prev.find(k);
    if (p == prev.end() || p->second == c.status) continue;
    const int o = p->second, n = c.status;
    histogram[std::to_string(o) + ">" + std::to_string(n)]++;
    const bool terminal = o == 2 || o == 6 || o == 7;
    const bool legal = terminal ? n == 7 && o != 7 : (n > o || (n == 2 && (o == 1 || o == 3 || o == 4)));
    if (!legal && violations++ == 0) {
      char b[96];
      std::snprintf(b, sizeof b, "contract %u (serial %u) status %d -> %d at %04u-%02u-%02u", unsigned(c.id), unsigned(c.serial), o, n, w.date & 0xFFFF,
                    w.date >> 16 & 0xFF, w.date >> 24);
      first = b;
      const auto wh = where.find(k);
      first += wh == where.end() ? std::string("; not a last-round contract at the previous look") : "; previous look: " + wh->second;
    }
  }
  prev = std::move(cur);
  where.clear();
  for (size_t l = 0; l < w.deals.lists.size(); ++l)
    for (size_t s = 0; s < w.deals.lists[l].size(); ++s) {
      std::string desc = "list " + std::to_string(l) + " slot " + std::to_string(s) + " lasts";
      std::vector<Key> keys;
      for (const Negotiation& n : w.deals.lists[l][s].negotiations) {
        const Contract* c = n.rounds.empty() ? nullptr : find_contract(w.deals.station, n.rounds.back().contract);
        if (!c) { desc += " dead"; continue; }
        desc += " " + std::to_string(c->id) + (c->kind == kContractTeam ? "T" : "P") + ":" + std::to_string(c->status) + "/k" +
                std::to_string(n.rounds.back().kind) + (c->buyout ? "B" : "");
        keys.push_back({c->id, c->serial});
      }
      for (const Key& k : keys) where[k] = desc;
    }
}

}  // namespace ia2
