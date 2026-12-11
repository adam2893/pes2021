// See user_answer.h. Provenance per step in the comments (Windows addresses; PS4 twins in db/seeds/ps4/functions.tsv).
#include "ml/user_answer.h"

#include <algorithm>
#include <optional>

#include "ml/accept_chance.h"
#include "ml/user_renewal.h"
#include "scout/club_pass.h"
#include "scout/day_calendar.h"

namespace pes::ml {
namespace {

Contract* find_mut(ContractStation& s, uint16_t id) {
  if (id == kNoContract) return nullptr;
  for (Contract& c : s.contracts)
    if (c.id == id) return &c;
  return nullptr;
}

struct Answer {
  enum class Kind { Outcome, Unsupported } kind = Kind::Outcome;
  int outcome = 0;    // ComAgent_AnswerOffer's value: 1 counter, 2 refused, 3 answered yes
  int chance = -1;
  bool drew = false;
  std::string why;
};

// The slot's TeamContract (sub_140EE2A50(slot, 1)): the first negotiation whose identity is a TeamContract.
const Contract* slot_team_contract(const ContractStation& s, const TrackerSlot& slot) {
  for (const Negotiation& n : slot.negotiations)
    if (const Contract* c = negotiation_identity(s, n); c && c->kind == kContractTeam) return c;
  return nullptr;
}

// ComAgent_AnswerGuard (0x140F2D830) for the user club buying, answer kind k (agent +0xAE8 is 0 outside the club pass's flush: probable).
bool answer_guard(const World& w, const Contract& c, uint32_t player, int k) {
  const uint32_t nib = w.players[player].w13c & 0xF;
  if (c.buyer == w.manager_club && (nib == 3 || nib == 6)) return true;
  if (k <= 1 && c.kind == kContractPlayer) {
    for (const TrackerSlot& slot : w.deals.lists[k == 0 ? 1 : 0])  // UserClubTracker_ListCount / ListSlot (list = k == 0)
      if (const Contract* tc = slot_team_contract(w.deals.station, slot);
          tc && std::find(tc->members.begin(), tc->members.end(), uint64_t(player)) != tc->members.end())
        return true;
    return false;
  }
  // sub_140F2C0E0: a TeamContract with a loan date and a BuyOutOption whose payload byte +0x10 is set.
  return c.kind == kContractTeam && !is_invalid_date(c.loan_date) && c.buyout && c.buyout->byte_10 != 0;
}

// ComAgent_AnswerStepCounterOrDecide (0x140F27A90): 0 yes, 2 refused, 1 counter. No draw.
int step_counter_or_decide(const World& w, const Contract& c, uint32_t player, bool hit, int k) {
  if (c.kind == kContractTeam) return c.members.empty() ? 1 : 2;
  if (k < 0 || k > 2) return 1;
  for (const TrackerSlot& slot : w.deals.lists[size_t(k)]) {
    const std::optional<uint32_t> subj = slot_subject(w.deals.station, slot);
    if (!subj || *subj != player) continue;
    const Contract* tc = slot_team_contract(w.deals.station, slot);
    if (!tc) continue;
    if (is_invalid_date(tc->loan_date)) return 1;
    return hit ? 0 : 2;
  }
  return 1;
}

Answer answer_offer(const World& w, const MlTables& t, const Negotiation& n, const Contract& c, uint32_t today,
                    pes::competition::Xorshift128& rng) {
  Answer a;
  auto unsupported = [&](std::string why) { a.kind = Answer::Kind::Unsupported; a.why = std::move(why); return a; };
  const uint32_t player = contract_player(c);
  if (player >= w.players.size()) return unsupported("answer: the contract's player is not held");
  if (c.buyer != w.manager_club || w.manager_club == 0xFFFFFFFFu)
    return unsupported("answer: only offers with the user club as buyer are covered (path I and T7 are not)");
  if (!c.members.empty()) return unsupported("answer: exchange players (the reservation lists of ComAgent_SendNegotiation) are not covered");
  const Player& pl = w.players[player];
  // a. ComAgent_Offer_Check (0x140F2C750), game kind 9 with the user club as buyer.
  if (pes::scout::player_unsignable(pl)) { a.outcome = 2; return a; }
  if (c.kind == kContractTeam && c.buyout && (pl.age & 0xFF) + 1 >= 45) { a.outcome = 2; return a; }
  // b. ComAgent_AnswerAgreesNibble3 (0x140F2C3B0).
  if ((pl.w13c & 0xF) == 3) { a.outcome = 3; return a; }
  // c. Answer kind: the negotiation word +0 is 0 for these offers; the last round's kind 1 -> 0.
  const int k = n.rounds.back().kind == 1 ? 0 : 1;
  // d. ComAgent_AnswerGuard.
  if (answer_guard(w, c, player, k)) { a.outcome = 3; return a; }
  // e. sub_140EE6B30: the rounds index.
  const uint32_t rounds = uint32_t(n.rounds.size());
  if ((k == 1 ? rounds >> 1 : (rounds - 1) >> 1) > 3) { a.outcome = 2; return a; }
  if (rounds > 1) return unsupported("answer: a negotiation with an earlier round (sub_140EE2A00's previous contract is not read)");
  // f. The chance (no draw), then exactly one Below(100).
  std::vector<std::string> issues;
  scout::DayCalendar cal(w, false, issues);
  const ChanceContext ctx{w, t, cal, today, issues};
  const std::optional<int> p = c.kind == kContractTeam ? club_accept_chance(ctx, c) : player_accept_chance(ctx, c);
  if (!p) return unsupported(issues.empty() ? "answer: the chance is not computable" : issues.back());
  a.chance = *p;
  const bool hit = int(rng.below(100)) < *p;
  a.drew = true;
  int r = answer_from_chance(hit, *p, rounds > 2);
  if (r == 1) r = step_counter_or_decide(w, c, player, hit, k);
  a.outcome = r == 0 ? 3 : r == 2 ? 2 : 1;
  return a;
}

void mark_boundary(World& w, uint16_t contract, uint32_t today) {
  if (!w.deals.first_unsupported.set()) w.deals.first_unsupported = {today, contract};
}

// ComAgent_PostNegotiationToStation (0x140F96DF0) with 2 or 3.
void post(World& w, Negotiation n, Contract& c, int status, uint32_t today, std::vector<std::string>* issues) {
  if (!sale_object_present(w)) return;
  const std::optional<uint32_t> b = answer_round_deadline(w, today);
  if (!b) { if (issues) issues->push_back("answer: the posted round's date needs events 5 and 8 (not held); nothing posted"); return; }
  c.status = uint8_t(status);
  const Round& last = n.rounds.back();
  n.rounds.push_back(Round{last.contract, uint8_t(last.kind == 1 ? 2 : 1), today, *b});
  add_negotiation(w.deals, 0, std::move(n));  // the user tracker replaces its copy (same subject)
}

// ComAgent_SendNegotiation (0x140F94600), stage = the contract kind.
void send(World& w, const MlTables& t, const Negotiation& n, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
          std::vector<std::string>* issues) {
  if (n.rounds.empty()) return;
  Contract* c = find_mut(w.deals.station, n.rounds.back().contract);
  if (!c || c->kind >= 4) return;
  int v = c->status;
  Answer a;
  if (v == 1) {
    // Checked before anything is drawn: the answer's posting needs the round date, so its absence is a fail-closed input as well.
    if (sale_object_present(w) && !answer_round_deadline(w, today)) {
      a = Answer{Answer::Kind::Unsupported, 0, -1, false, "answer: the posted round's date needs events 5 and 8 (not held)"};
    } else {
      a = answer_offer(w, t, n, *c, today, rng);
    }
    if (a.kind == Answer::Kind::Unsupported) {
      if (issues) issues->push_back(a.why + " (contract " + std::to_string(c->id) + "; no draw, nothing posted; RNG not the game's from here)");
      mark_boundary(w, c->id, today);
      return;
    }
    v = a.outcome;
    if (r) r->answers.push_back({c->id, uint8_t(v), a.chance, a.drew});
  }
  const uint8_t round_kind = n.rounds.back().kind;
  if (v == 2) {
    post(w, n, *c, 2, today, issues);
  } else if (v == 3 || v == 4) {
    const bool excluded = (c->kind >= 2 && c->kind <= 3 && round_kind == 1) || (c->kind <= 1 && round_kind == 2);
    if (!excluded) post(w, n, *c, 3, today, issues);
  } else if (v == 1) {
    if (issues)
      issues->push_back("answer: counter-offer for contract " + std::to_string(c->id) +
                        " (sub_140F289E0, U2c) not ported: its draws are not taken, nothing posted, the contract stays at status 1; RNG not the game's from here");
    mark_boundary(w, c->id, today);
  }
}

}  // namespace

std::optional<uint32_t> answer_round_deadline(const World& w, uint32_t today) {
  if (day_has_event(w, today, kEventSummerWindowEnd) || day_has_event(w, today, kEventWinterWindowEnd)) return today;
  return next_contract_window_end(w, today);
}

bool sale_object_present(const World&) { return true; }

int answer_from_chance(bool hit, int p, bool many) {
  if (p >= 70) return hit ? 0 : 1;
  if (p >= 50) return (many && !hit) ? 2 : 1;
  return hit ? 1 : 2;
}

bool agent_lists_empty(const UserDeals& d) {
  return std::all_of(d.agent_lists.begin(), d.agent_lists.end(), [](const auto& l) { return l.empty(); });
}

void deliver_negotiation(World& w, const MlTables& t, const Negotiation& n, uint32_t today, pes::competition::Xorshift128* rng,
                         DealsReport* r, std::vector<std::string>* issues) {
  if (n.rounds.empty() || n.rounds.back().kind != 1) return;
  const Contract* c = find_contract(w.deals.station, n.rounds.back().contract);
  if (!c || !(c->status == 1 || c->status == 2 || c->status == 4) || c->kind >= 4) return;
  if (n.rounds.back().date_b == today) {
    if (rng) { send(w, t, n, today, *rng, r, issues); return; }
    if (issues) issues->push_back("answer: due today but no RNG was given; queued for the day's SendDueNegotiations instead");
  }
  w.deals.agent_lists[c->kind].push_back(n);
}

void send_due_negotiations(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
                           std::vector<std::string>* issues) {
  for (auto& list : w.deals.agent_lists) {
    for (size_t i = 0; i < list.size();) {
      // The game never advances past an entry without rounds (Hex-Rays: no exit); none is ever queued here (deliver_negotiation).
      const uint32_t b = list[i].rounds.empty() ? kDateInvalid : list[i].rounds.back().date_b;
      if (is_invalid_date(b) || !date_before(today, b)) {
        const Negotiation n = list[i];
        list.erase(list.begin() + std::ptrdiff_t(i));  // erased whatever the answer (the game erases after sending)
        send(w, t, n, today, rng, r, issues);
      } else {
        ++i;
      }
    }
  }
}

}  // namespace pes::ml
