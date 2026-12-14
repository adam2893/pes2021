#include "audit_script.h"

#include <algorithm>
#include <cstdio>

#include "ml/date.h"
#include "ml/user_answer.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_tracker.h"
#include "scout/day_calendar.h"

using namespace pes::ml;

namespace ia2 {

namespace {

constexpr uint32_t kMsgUserMoveRecorded = 0x10C0015;  // MLTransfer_PostUserMove, posted per executed move of the user club (user_commands.cpp)
constexpr int kMinSeniorAge = 20;                      // "senior" of the purchases rule (spec section 2): age 20 or more
constexpr int64_t kWeekDays = 7;
constexpr size_t kSquadMax = 40;  // the squad limit; the game's UI pre-check (not ported, user_offer.h) keeps a user from buying past it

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

void plan_purchases(const World& w, const MlTables& t, const ScriptState& st, std::vector<Action>& out) {
  std::set<uint32_t> open_clubs;  // sellers with a negotiation still open (status 1, 3 or 4)
  const Team* user = w.team_of(w.manager_club);
  if (!user) return;
  const size_t held = user->roster.size() + w.deals.queued.size() + w.deals.queued_b.size();  // squad places taken or promised
  size_t agreed = 0;                                                                          // CPU-agreed slots (each claims a place)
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
    if (!waiting && all3 && lasts.size() == 2 && lasts[0]->kind != lasts[1]->kind) {
      if (held + agreed >= kSquadMax) continue;  // no place: the agreement lapses
      ++agreed;
      Action a;
      a.kind = Action::Kind::AcceptPurchase;
      a.slot = i;
      a.contract_a = lasts[0]->id;
      a.contract_b = lasts[1]->id;
      out.push_back(a);
    } else if (counter && user_rounds == 1) {  // one re-offer at the counter's terms; a second counter: nothing
      Action a;
      a.kind = Action::Kind::Reoffer;
      a.list = 0;
      a.slot = i;
      out.push_back(a);
    }
  }
  std::vector<std::string> issues;
  pes::scout::DayCalendar cal(w, false, issues);
  const int64_t week = day_number(w.date) / kWeekDays;
  if (held + agreed >= kSquadMax) return;  // no place for one more
  if (week == st.last_offer_week || !cal.window_open(w.date) || !w.finance.loaded) return;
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
      const std::optional<int32_t> fee = offer_transfer_fee(w, t, cal, idx, w.manager_club, club, false, false, w.date, issues);
      if (!fee || *fee <= 0 || *fee > w.finance.transfer) continue;
      if (!best || *fee < best_fee || (*fee == best_fee && idx < *best)) { best = idx; best_fee = *fee; }
    }
    if (!best) continue;
    Action a;
    a.kind = Action::Kind::Offer;
    a.player = *best;
    a.seller = club;
    out.push_back(a);
    return;
  }
}

void plan_incoming(const World& w, std::vector<Action>& out) {
  for (size_t i = 0; i < w.deals.lists[1].size(); ++i) {
    std::vector<const Contract*> lasts;
    bool waiting;
    int k;  // the user's re-offers so far (kind-2 rounds)
    if (!lasts_of(w, w.deals.lists[1][i], lasts, waiting, k, 2) || waiting || k >= 3) continue;
    if (!std::all_of(lasts.begin(), lasts.end(), [](const Contract* c) { return c->status == 1; })) continue;  // agreed, refused or closed: nothing
    Action a;
    a.kind = Action::Kind::Reoffer;
    a.list = 1;
    a.slot = i;
    if (k == 0) {  // the first re-offer asks 25 % more; later ones take the CPU's counter as it stands
      for (const Contract* c : lasts)
        if (c->kind == kContractTeam) a.fee = int32_t(int64_t(c->fee) * 5 / 4);
    }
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
  return std::nullopt;
}

const char* scenario_name(Scenario s) {
  switch (s) {
    case Scenario::None: return "none";
    case Scenario::Renewals: return "renewals";
    case Scenario::Purchases: return "purchases";
    case Scenario::IncomingCounter: return "incoming_counter";
  }
  return "?";
}

std::vector<Action> plan(const World& w, const MlTables& t, Scenario s, const ScriptState& st) {
  std::vector<Action> out;
  if (w.manager_club == 0xFFFFFFFFu) return out;
  if (s == Scenario::Purchases) plan_purchases(w, t, st, out);
  if (s == Scenario::IncomingCounter) plan_incoming(w, out);
  return out;
}

ScriptWatch::ScriptWatch() {
  for (const char* k : {"transfer", "reoffer0", "reoffer1", "accept_purchase", "accept_offer"})
    for (const char* r : {"attempted", "done", "invalid", "unsupported"}) counts.n[std::string("cmd.") + k + "." + r];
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
    } else {
      UserCommand c;
      if (a.kind == Action::Kind::Offer) {
        kind = "transfer";
        c.id = kCmdOfferTransfer;
        c.player = a.player;
        c.player_id = w.players[a.player].id30;
        c.buyer = w.manager_club;
        c.seller = a.seller;
        st.last_offer_week = day_number(w.date) / kWeekDays;  // the week is used up whatever the result
      } else if (a.kind == Action::Kind::AcceptPurchase) {
        kind = "accept_purchase";
        c.id = kCmdAcceptPurchase;
        c.contract_a = a.contract_a;
        c.contract_b = a.contract_b;
        c.slot = uint32_t(a.slot);
      } else {
        kind = "accept_offer";
        c.id = kCmdAcceptOffer;
        c.contract_a = a.contract_a;
        c.contract_b = a.contract_b;
      }
      const CommandReport rep = run_user_command(w, t, c, &dr, &gen);
      res = rep.result == CommandResult::Done ? 0 : rep.result == CommandResult::Invalid ? 1 : 2;
      issues = rep.issues;
    }
    // OfferReport::Result is Done, Invalid, Unsupported in that order too.
    watch.counts.add("cmd." + kind + ".attempted");
    watch.counts.add("cmd." + kind + "." + result_name(res));
    if (res != 0 && !issues.empty()) watch.counts.reasons.emplace(kind + "." + result_name(res), issues.back());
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
    }
  }
  prev = std::move(cur);
}

}  // namespace ia2
