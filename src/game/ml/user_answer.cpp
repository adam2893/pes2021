// See user_answer.h. Provenance per step in the comments (Windows addresses; PS4 twins in db/seeds/ps4/functions.tsv).
#include "ml/user_answer.h"

#include <algorithm>
#include <array>
#include <optional>

#include "ml/accept_chance.h"
#include "ml/contract_offer.h"
#include "ml/user_offer.h"
#include "ml/user_renewal.h"
#include "scout/club_pass.h"
#include "ml/x86_convert.h"
#include "scout/day_calendar.h"

namespace pes::ml {

bool user_offer_check_refuses(const Player& p, bool team_with_buyout) {
  return pes::scout::player_unsignable(p) || (team_with_buyout && (p.age & 0xFF) + 1 >= 45);
}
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
  int k = 0;          // the answer kind (the counter builder's argument)
  bool hit = false;
  bool many = false;  // more than two rounds
  int score = 0;      // answer kind 2: ComAgent_NegotiationRenewalScore (0x140F7F0F0), read before the draw
  bool seller_user = false;        // A7 I4: the user club is the seller (an incoming offer)
  bool incoming_pc = false;        // A7 I3b: the PlayerContract of an incoming offer (the player's answer to the CPU buyer)
  const Contract* prev = nullptr;  // the previous round's contract (sub_140EE2A00(neg, any kind, back 1)); nullptr: one round
};

// ComAgent_AnswerGuard (0x140F2D830) for the user club buying, answer kind k (agent +0xAE8 is 0 outside the club pass's flush: probable).
// `anchor`: the negotiation's +24 contract handle (sub_140F2C0E0 is its getter), which the last test reads. The exercise sets it to the
// loan TeamContract (session 118); for the other producers the port uses the round's contract (their +24 is not read).
bool answer_guard(const World& w, const Contract& c, uint32_t player, int k, const Contract* anchor, uint32_t today) {
  const uint32_t nib = w.players[player].w13c & 0xF;
  if (c.buyer == w.manager_club && (nib == 3 || nib == 6)) return true;
  // Kind 2 (session 143, IDA decompile): today has calendar event 6 or 3 and the player's tracker entry state (+8) is 1 -> yes; then the
  // shared +24 test below.
  if (k == 2 && (day_has_event(w, today, kEventRenewals) || day_has_event(w, today, kEventSummerWindowStart))) {
    const auto st = w.deals.entry_state.find(player);
    if (st != w.deals.entry_state.end() && st->second == kEntryRequested) return true;
  }
  if (k <= 1 && c.kind == kContractPlayer) {
    for (const TrackerSlot& slot : w.deals.lists[k == 0 ? 1 : 0])  // UserClubTracker_ListCount / ListSlot (list = k == 0)
      if (const Contract* tc = slot_round_contract(w.deals.station, slot, kContractTeam, 0);  // 0x140F2DADD: (1, 0)
          tc && std::find(tc->members.begin(), tc->members.end(), uint64_t(player)) != tc->members.end())
        return true;
    return false;
  }
  // The +24 contract: a TeamContract with a loan date and a BuyOutOption whose payload byte +0x10 is set (an exercised buy-out).
  const Contract& g = anchor ? *anchor : c;
  return g.kind == kContractTeam && !is_invalid_date(g.loan_date) && g.buyout && g.buyout->byte_10 != 0;
}

// ComAgent_AnswerStepCounterOrDecide (0x140F27A90): 0 yes, 2 refused, 1 counter. No draw.
int step_counter_or_decide(const World& w, const Contract& c, uint32_t player, bool hit, int k) {
  if (c.kind == kContractTeam) return c.members.empty() ? 1 : 2;
  if (k < 0 || k > 2) return 1;
  for (const TrackerSlot& slot : w.deals.lists[size_t(k)]) {
    const std::optional<uint32_t> subj = slot_subject(w.deals.station, slot);
    if (!subj || *subj != player) continue;
    const Contract* tc = slot_round_contract(w.deals.station, slot, kContractTeam, 0);  // 0x140F27C1C: (1, 0)
    if (!tc) continue;
    if (is_invalid_date(tc->loan_date)) return 1;
    return hit ? 0 : 2;
  }
  return 1;
}

Answer answer_offer(const World& w, const MlTables& t, const Negotiation& n, const Contract& c, uint32_t today,
                    pes::competition::Xorshift128& rng, const Contract* anchor) {
  Answer a;
  auto unsupported = [&](std::string why) { a.kind = Answer::Kind::Unsupported; a.why = std::move(why); return a; };
  const uint32_t player = contract_player(c);
  if (player >= w.players.size()) return unsupported("answer: the contract's player is not held");
  // A7 I4: an incoming offer's re-offer by the user: the buyer is a CPU club, the seller (subject) the user club (club contracts only).
  const bool seller_user = w.manager_club != 0xFFFFFFFFu && c.buyer != w.manager_club && c.kind == kContractTeam &&
                           uint32_t(c.subject) == w.manager_club;
  // A7 I3b: an incoming offer's PlayerContract (a CPU buyer, a player held by the user club: PlayerEvent_DailyStep_ML's filter), answered
  // by the agent at the flush (criteria reading 7).
  const bool incoming_pc = w.manager_club != 0xFFFFFFFFu && c.buyer != w.manager_club && c.kind == kContractPlayer &&
                           (w.players[player].team0 == w.manager_club || (w.players[player].w13c & 0xF) == 3);
  if ((c.buyer != w.manager_club && !seller_user && !incoming_pc) || w.manager_club == 0xFFFFFFFFu)
    return unsupported("answer: only offers with the user club as buyer or seller are covered (T7 is not)");
  a.seller_user = seller_user;
  a.incoming_pc = incoming_pc;
  if (seller_user && !c.members.empty()) return unsupported("answer: an incoming offer with exchange players is not covered");
  const Player& pl = w.players[player];
  // a. ComAgent_Offer_Check (0x140F2C750), game kind 9 with the user club as buyer; an exchange player who cannot sign refuses it too.
  if (user_offer_check_refuses(pl, c.kind == kContractTeam && c.buyout.has_value()) ||
      std::any_of(c.members.begin(), c.members.end(), [&](uint64_t m) { return user_offer_check_refuses(w.players[size_t(m)], false); })) {
    a.outcome = 2;
    return a;
  }
  // b. ComAgent_AnswerAgreesNibble3 (0x140F2C3B0): the user club buying -> yes when the player's nibble is 3; a CPU buyer -> yes for a
  // PlayerContract (contract vtable +0x50 is 0 for it: 0x140421F40 `xor eax, eax`) and for a TeamContract whose seller is not the user
  // club. No draw (probe 107: 8 incoming PlayerContracts of user players answered 3, 0 Below(100) in 9918 answers; session 141).
  if (c.buyer == w.manager_club ? (pl.w13c & 0xF) == 3 : !seller_user) { a.outcome = 3; return a; }
  // c. Answer kind: the negotiation word +0 (1 -> 2, else the last round's kind 1 -> 0, 2 -> 1). The port marks no word: a renewal
  // negotiation (word 1 in probes 106, 109-111) is the only producer of a PlayerContract the user club buys for its own player
  // (ComAgent_IsUserRenewal), so that test stands for the word (session 143; probable).
  const bool renewal = is_user_renewal(w, c);
  const int k = renewal ? 2 : n.rounds.back().kind == 1 ? 0 : 1;
  // d. ComAgent_AnswerGuard.
  if (answer_guard(w, c, player, k, anchor, today)) { a.outcome = 3; return a; }
  // e. sub_140EE6B30: the rounds index (kind 1 rounds / 2, every other kind (rounds - 1) / 2).
  const uint32_t rounds = uint32_t(n.rounds.size());
  if ((k == 1 ? rounds >> 1 : (rounds - 1) >> 1) > 3) { a.outcome = 2; return a; }
  // The previous contract: the round one before the last, any kind (sub_140EE2A00 -> sub_140EE3B40). The game holds it by handle; the port
  // finds it in the station, so one no longer registered fails closed here, before the draw.
  if (rounds > 1) {
    a.prev = find_contract(w.deals.station, n.rounds[rounds - 2].contract);
    if (!a.prev) return unsupported("answer: the previous round's contract is no longer registered (its terms are not held)");
  }
  // f. The chance (no draw), then exactly one Below(100). ComAgent_AcceptChance (0x140F7DE50): the club's chance takes no previous
  // contract; the player's takes it only when it is a PlayerContract.
  std::vector<std::string> issues;
  scout::DayCalendar cal(w, false, issues);
  const ChanceContext ctx{w, t, cal, today, issues, &rng};
  const Contract* prev_pc = a.prev && a.prev->kind == kContractPlayer ? a.prev : nullptr;
  const std::optional<int> p = c.kind == kContractTeam ? club_accept_chance(ctx, c) : player_accept_chance(ctx, c, prev_pc);
  if (!p) return unsupported(issues.empty() ? "answer: the chance is not computable" : issues.back());
  a.chance = *p;
  if (k == 2) {  // the score AnswerFromChance and the counter builder take (no draw)
    const std::optional<int> s = negotiation_renewal_score(w, t, c);
    if (!s) return unsupported("answer: the renewal score is not computable (UserClub_RenewalScore)");
    a.score = *s;
  }
  const bool hit = int(rng.below(100)) < *p;
  a.drew = true;
  a.k = k;
  a.hit = hit;
  a.many = rounds > 2;
  int r = answer_from_chance(k, hit, *p, a.many, a.score);
  if (r == 1) r = step_counter_or_decide(w, c, player, hit, k);
  a.outcome = r == 0 ? 3 : r == 2 ? 2 : 1;
  return a;
}

// sub_140F289E0 (PS4 0x1219700). The counter is a copy of the offer (status, buyer, status date, payload and options) with new terms from
// one draw, then capped by the previous round's contract (U2d). nullopt + `why`: not covered, nothing drawn.
std::optional<Contract> build_counter(const World& w, const MlTables& t, const Contract& c, const Answer& a, pes::competition::Xorshift128& rng,
                                      std::string& why) {
  const bool team = c.kind == kContractTeam;
  const std::optional<CounterFactors> f = counter_factors(team, a.k, a.chance, a.hit, a.many, a.score);
  if (!f) { why = "answer: counter-offer of answer kind " + std::to_string(a.k) + " (no factor table read for it)"; return std::nullopt; }
  Contract n = c;
  n.id = kNoContract;
  if (team) {
    // sub_140F31BD0: the fee draw on the first fee, capped by UserOffer_FeeCap(player, seller) when the cap is positive; then the fee less
    // the exchange players' values (none: an offer with one is never countered, step_counter_or_decide).
    const std::optional<int32_t> cap = offer_fee_cap(w, t, c.player, uint32_t(c.subject));
    if (!cap) { why = "answer: the counter's fee cap needs a user-squad player's asking price (tracker entry +0x10, not held)"; return std::nullopt; }
    int32_t fee = counter_scale(c.fee_first, f->lo, f->hi, rng);
    if (*cap > 0 && fee > *cap) fee = *cap;
    n.fee_first = n.fee = fee;  // +0xC gross, +0x10 net of exchange players: equal here
    // Previous-contract rule (PS4 0x1219700 prints the same): k 0, the offer below the previous counter and the previous counter below
    // this one -> the previous terms (first fee and fee); k 1, the previous first fee above this one -> the same copy. The cap is not
    // re-applied.
    if (a.prev && a.prev->kind == kContractTeam &&
        ((a.k == 0 && c.fee_first < a.prev->fee_first && a.prev->fee_first < n.fee_first) || (a.k == 1 && a.prev->fee_first > n.fee_first))) {
      n.fee_first = n.fee = a.prev->fee_first;
      n.fee = a.prev->fee;
    }
  } else {
    // sub_140F31280 (PS4 0x121C440, U2e criteria 1.2). flag != 0: of the candidates (kind 0), (kind 1), then (kind 3) for a registered
    // position <= 3 else (kind 2), the first with the lowest renewal option chance. The counter has an option of that kind: the draw uses
    // (lo2, hi2). It has none: the option is added (value max(5, cvtt(wage x c)), fixed: payload byte +12 = 1) and the draw uses (lo, hi).
    bool found = false;
    if (f->flag) {
      const uint32_t p = uint32_t(c.subject);
      const Team* club = w.user_team();  // the probability functions rank inside the user club
      if (!club || p >= w.players.size() || p >= w.dev.size()) {
        why = "answer: the counter's bonus choice needs the user club and the player's record";
        return std::nullopt;
      }
      const int last = w.dev[p].f[0] <= 3 ? 3 : 2;  // Player_GetField(record, 0, 12): the registered position
      const std::array<int, 3> kinds = {0, 1, last};
      int kind = kinds[0], low = renewal_option_chance(w, t, *club, p, kinds[0]);
      for (size_t i = 1; i < kinds.size(); ++i) {
        const int ch = renewal_option_chance(w, t, *club, p, kinds[i]);
        if (low > ch) { low = ch; kind = kinds[i]; }  // strict: the earlier candidate keeps a tie
      }
      found = n.options[size_t(kind)] != 0;  // 0x140F21930: an option of that kind (every kept option is non-zero)
      if (!found) {
        constexpr std::array<float, 4> kAddFactor = {0.002f, 0.003f, 0.004f, 0.004f};  // by kind (Windows asm; PS4 decompile)
        n.options[size_t(kind)] = std::max<int32_t>(5, cvtt(float(c.wage) * kAddFactor[size_t(kind)]));
        n.option_fixed[size_t(kind)] = true;
      }
    }
    n.wage = found ? counter_scale(c.wage, f->lo2, f->hi2, rng) : counter_scale(c.wage, f->lo, f->hi, rng);
    // Previous-contract rule: the offer's wage below the previous one and that below the counter's -> the previous wage.
    if (a.prev && a.prev->kind == kContractPlayer && c.wage < a.prev->wage && a.prev->wage < n.wage) n.wage = a.prev->wage;
  }
  return n;
}

void mark_boundary(World& w, uint16_t contract, uint32_t today) {
  if (!w.deals.first_unsupported.set()) w.deals.first_unsupported = {today, contract};
}

// ComAgent_PostNegotiationToStation (0x140F96DF0) with 2 or 3.
// With 1 (`counter` given) the offer's status is not written: the counter goes to the station queue and ContractStation_Step registers it
// with status 1 (0x140F51530, lookup -1 -> RegisterContract(.., 1)); the new round names the counter.
void post(World& w, Negotiation n, Contract& c, int status, uint32_t today, std::vector<std::string>* issues,
          const Contract* counter = nullptr) {
  if (!sale_object_present(w)) return;
  const Round last = n.rounds.back();
  const uint8_t next_kind = last.kind == 1 ? 2 : 1;
  const std::optional<uint32_t> b = round_deadline(w, today, next_kind, counter ? *counter : c);  // the counter copies buyer and subject
  if (!b) { if (issues) issues->push_back("answer: the posted round's date needs events 5 and 8 (not held); nothing posted"); return; }
  uint16_t round_contract = last.contract;
  if (counter) {
    round_contract = register_contract(w.deals.station, *counter, 1);
    if (round_contract == kNoContract) { if (issues) issues->push_back("answer: the station's u16 ids are exhausted; counter not posted"); return; }
  } else {
    c.status = uint8_t(status);
  }
  n.rounds.push_back(Round{round_contract, next_kind, today, *b});
  add_negotiation(w.deals, 0, std::move(n));  // the user tracker replaces its copy (same subject)
}

// A player the user club is selling refuses the buyer's PlayerContract (only an unsignable player does: ComAgent_AnswerAgreesNibble3 agrees
// to every other, so a counter cannot occur). The answer's kind-2 round reaches the CPU buyer's ComAgent_RunDealStep and, at status 2,
// ComAgent_OnCounterOffer (0x140F95500): every last contract of the group gets status 2; a contract whose round ends with the window (the
// TeamContract) is purged from the agent's lists, another (the PlayerContract) is closed today. The user's own slot closes at the next
// tracker step (status 2). Static, probable (session 146).
void refused_by_sold_player(World& w, uint16_t contract, DealsReport* r) {
  const std::optional<std::vector<uint16_t>> parts = agent_group_last_contracts(w.deals, contract);
  if (!parts) return;
  for (uint16_t id : *parts) find_mut(w.deals.station, id)->status = 2;
  for (uint16_t id : *parts) {
    const Contract* c = find_contract(w.deals.station, id);
    if (!c) continue;
    if (round_uses_window_end(w.manager_club, 1, *c)) agent_purge(w.deals, id);
    else on_slot_closed(w.deals, Negotiation{{Round{id, 1, kDateInvalid, kDateInvalid}}}, kDateInvalid, kDateInvalid, r);
  }
}

// ComAgent_SendNegotiation's exchange part (0x140F94600), before the round of an agreement or a counter is posted: the round's exchange players
// against the previous round's. One no longer offered: his contract with the seller closes today. A new one: the seller's agent makes his
// contract (0x140F32C70, ComAgent_BuildContractOffer: the end date may draw), in the TeamContract's group, on list 4. The agent answers it
// yes at once (ComAgent_AnswerAgreesNibble3, no draw); it joins the user's slot when the user accepts (0x10C0012). Static, probable
// (session 146). False: the end date's events are not held (nothing changed).
bool settle_exchange(World& w, const MlTables& t, const Negotiation& n, const Contract& offer, uint32_t today, pes::competition::Xorshift128& rng,
                     DealsReport* r) {
  UserDeals& d = w.deals;
  const Contract tc = offer;  // a copy: registering moves the station's storage
  const uint32_t seller = uint32_t(tc.subject);
  std::vector<uint64_t> before;
  if (n.rounds.size() > 1)
    if (const Contract* p = find_contract(d.station, n.rounds[n.rounds.size() - 2].contract); p && p->kind == kContractTeam) before = p->members;
  for (uint64_t m : before)
    if (!team_contract_includes(tc, m))
      if (const Negotiation* old = exchange_negotiation(d, m, seller)) on_slot_closed(d, Negotiation(*old), today, today, r);
  for (uint64_t m : tc.members) {
    if (std::find(before.begin(), before.end(), m) != before.end()) continue;
    const std::optional<uint32_t> end = contract_offer_end(w, t, uint32_t(m), seller, today, rng);
    if (!end) return false;
    Contract pc;
    pc.kind = kContractPlayer;
    pc.buyer = seller;
    pc.subject = m;
    pc.end = *end;
    pc.wage = setup_player_wage(w, t, uint32_t(m), seller);
    pc.offer_value = offer_value(w, t, uint32_t(m), seller);
    const uint16_t id = register_contract(d.station, std::move(pc), 3);
    const auto first = std::find_if(n.rounds.begin(), n.rounds.end(), [&](const Round& x) { return find_contract(d.station, x.contract); });
    const Contract* anchor = find_contract(d.station, first->contract);
    agent_post(d, Negotiation{{Round{id, 1, today, today}}}, {anchor->id, anchor->serial}, w.manager_club);
    if (r) r->station_messages.push_back({kMsgOfferRound, id});
  }
  return true;
}

// ComAgent_SendNegotiation (0x140F94600). `stage` = the agent list the entry came from (0..3): the contract kind for a kind-1 round, the
// contract kind + 2 for a kind-2 round to the CPU (A7 I4b reading 1.2); only the status 3 / 4 excluded test reads it.
void send(World& w, const MlTables& t, const Negotiation& n, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
          std::vector<std::string>* issues, int stage, const Contract* anchor = nullptr) {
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
      a = answer_offer(w, t, n, *c, today, rng, anchor);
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
  if (v != 2 && c->kind == kContractTeam && c->buyer == w.manager_club) {
    const uint16_t id = c->id;
    if (!settle_exchange(w, t, n, *c, today, rng, r)) {
      if (issues) issues->push_back("answer: the exchange player's contract end needs events 5 and 8 (contract " + std::to_string(id) + "; nothing posted)");
      mark_boundary(w, id, today);
      return;
    }
    c = find_mut(w.deals.station, id);
  }
  if (v == 2) {
    const uint16_t id = c->id;
    post(w, n, *c, 2, today, issues);
    if (a.incoming_pc) refused_by_sold_player(w, id, r);
  } else if (v == 3 || v == 4) {
    const bool excluded = (stage >= 2 && stage <= 3 && round_kind == 1) || (stage <= 1 && round_kind == 2);
    if (!excluded) post(w, n, *c, 3, today, issues);
    // An incoming PlayerContract (I3b): the kind-2 round reaches the CPU's RunDealStep -> ProcessDeal, which finds the group's TeamContract
    // still at status 1 and does nothing; the user receiver's list 0 adds nothing (criteria reading 8). Nothing more to run here.
    if (a.seller_user) {  // the CPU's RunDealStep -> ProcessDeal on the user's own player is I3b (probe 103 V6): never executed
      if (issues) issues->push_back("agreed incoming counter: execution is I3b (probe 103 V6) (contract " + std::to_string(c->id) + "; posted, not executed)");
      mark_boundary(w, c->id, today);
    }
  } else if (v == 1) {
    std::string why;
    const std::optional<Contract> counter = build_counter(w, t, *c, a, rng, why);
    if (!counter) {
      if (issues) issues->push_back(why + " (contract " + std::to_string(c->id) + "; the counter's draw is not taken, nothing posted; RNG not the game's from here)");
      mark_boundary(w, c->id, today);
      return;
    }
    post(w, n, *c, 1, today, issues, &*counter);
  }
}

}  // namespace

std::optional<uint32_t> answer_round_deadline(const World& w, uint32_t today) {
  if (day_has_event(w, today, kEventSummerWindowEnd) || day_has_event(w, today, kEventWinterWindowEnd)) return today;
  return next_contract_window_end(w, today);
}

std::optional<uint32_t> round_deadline(const World& w, uint32_t today, uint8_t round_kind, const Contract& c) {
  if (!round_uses_window_end(w.manager_club, round_kind, c)) return today;
  return answer_round_deadline(w, today);
}

bool sale_object_present(const World&) { return true; }

std::optional<CounterFactors> counter_factors(bool team, int k, int c, bool hit, bool many, int score) {
  // Assembly of sub_140F289E0 (0x140F28E6B, 0x140F28FE3, 0x140F297B7; Hex-Rays drops these float arguments); PS4 0x1219700 prints the same.
  auto k0 = [&](CounterFactors r) -> CounterFactors {
    if (c >= 50) return r;
    if (c >= 30) return {1.2f, many ? 1.4f : 1.3f};
    return many ? CounterFactors{1.5f, 2.0f} : CounterFactors{1.2f, 1.3f};
  };
  if (team && k == 0) {
    if (c >= 70) return CounterFactors{1.05f, 1.15f};
    return k0(hit ? CounterFactors{1.05f, 1.15f} : CounterFactors{1.2f, 1.3f});
  }
  if (team && k == 1) {
    if (c >= 50) return CounterFactors{0.85f, 0.95f};
    if (c >= 30) return CounterFactors{0.7f, 0.8f};
    return CounterFactors{0.6f, 0.7f};
  }
  if (!team && k == 0) {
    if (c >= 70) return CounterFactors{1.0f, 1.0f, true, 1.05f, 1.15f};
    return k0(hit ? CounterFactors{1.05f, 1.15f} : CounterFactors{1.05f, 1.15f, true, 1.2f, 1.3f});
  }
  if (!team && k == 2) {
    // Answer kind 2, the user's renewal (assembly 0x140F296D2..0x140F297B2, .rdata floats; session 143): by the score
    // (ComAgent_NegotiationRenewalScore) and the chance.
    const CounterFactors near{1.0f, 1.0f, true, 1.05f, 1.15f};
    if (score >= 21) return c >= 80 ? near : CounterFactors{1.3f, 1.7f, true, 1.15f, 1.4f};
    if (score >= -20) return c >= 80 ? near : CounterFactors{1.3f, 1.7f, true, 1.3f, 2.0f};
    return c >= 70 ? CounterFactors{1.0f, 1.0f, true, 1.15f, 1.4f} : CounterFactors{1.3f, 1.7f, true, 1.3f, 2.0f};
  }
  // Team k 2 / player k 1 post an undrawn copy in the game: not covered.
  return std::nullopt;
}

int32_t counter_scale(int32_t v, float lo, float hi, pes::competition::Xorshift128& rng) {
  // sub_140F31BD0 / sub_140F31280 (assembly 0x140F31C69, 0x140F31B13): single precision, truncating conversions.
  const int32_t lo100 = cvtt(lo * 100.0f);
  const int32_t n = cvtt(hi * 100.0f) - lo100;
  const int32_t r = int32_t(rng.below(uint32_t(n)));
  return cvtt(float(v) * (float(r + lo100) / 100.0f));
}

int answer_from_chance(int k, bool hit, int p, bool many, int score) {
  if (k == 2) {  // the renewal: 80, or 70 when the score is below -20 (assembly session 140; score sub_140F7F0F0)
    if (p >= (score < -20 ? 70 : 80)) return hit ? 0 : 1;
    return hit ? 1 : 2;
  }
  if (p >= 70) return hit ? 0 : 1;
  if (p >= 50) return (k == 0 && many && !hit) ? 2 : 1;  // kind 1 ignores `many` (0x140F2C301, assembly session 140)
  return hit ? 1 : 2;
}

bool agent_lists_empty(const UserDeals& d) {
  return std::all_of(d.agent_lists.begin(), d.agent_lists.end(), [](const auto& l) { return l.empty(); });
}

void deliver_negotiation(World& w, const MlTables& t, const Negotiation& n, uint32_t today, pes::competition::Xorshift128* rng,
                         DealsReport* r, std::vector<std::string>* issues, const Contract* anchor) {
  if (n.rounds.empty() || n.rounds.back().kind > 2) return;
  const bool to_cpu = n.rounds.back().kind == 2;  // ComAgent_RunDealStep (0x140F95A80), A7 I4b reading 1.2
  const Contract* c = find_contract(w.deals.station, n.rounds.back().contract);
  if (!c || c->kind >= 4) return;
  // Kind 2: only status 1 is ported (status 2 -> OnCounterOffer and 3 / 4 -> ProcessDeal are not: nothing happens here).
  if (to_cpu ? c->status != 1 : !(c->status == 1 || c->status == 2 || c->status == 4)) return;
  const int stage = c->kind + (to_cpu ? 2 : 0);
  if (n.rounds.back().date_b == today) {
    if (rng) { send(w, t, n, today, *rng, r, issues, stage, anchor); return; }
    if (issues) issues->push_back("answer: due today but no RNG was given; queued for the day's SendDueNegotiations instead");
  }
  w.deals.agent_lists[size_t(stage)].push_back(n);
}

void send_due_negotiations(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
                           std::vector<std::string>* issues) {
  for (size_t stage = 0; stage < w.deals.agent_lists.size(); ++stage) {
    auto& list = w.deals.agent_lists[stage];
    for (size_t i = 0; i < list.size();) {
      // The game never advances past an entry without rounds (Hex-Rays: no exit); none is ever queued here (deliver_negotiation).
      const uint32_t b = list[i].rounds.empty() ? kDateInvalid : list[i].rounds.back().date_b;
      if (is_invalid_date(b) || !date_before(today, b)) {
        const Negotiation n = list[i];
        list.erase(list.begin() + std::ptrdiff_t(i));  // erased whatever the answer (the game erases after sending)
        send(w, t, n, today, rng, r, issues, int(stage));
      } else {
        ++i;
      }
    }
  }
}

}  // namespace pes::ml
