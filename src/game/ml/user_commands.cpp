#include "ml/user_commands.h"

#include <algorithm>
#include <array>

#include "ml/date.h"
#include "ml/squad_meter.h"
#include "ml/user_offer.h"
#include "ml/user_training.h"
#include "ml/user_renewal.h"
#include "scout/day_calendar.h"

namespace pes::ml {
namespace {

constexpr uint32_t kMsgDealList0 = 0x10C0007;  // SdComponent_PostDeal_B -> station -> TransferManager (mode 0)
constexpr uint32_t kMsgUserMove = 0x10C0015;   // MLTransfer_PostUserMove
constexpr uint32_t kManagerMsgJoined = 28;     // posted by the SdComponent 0x10C0015 handler for a join (with 65 before it)
constexpr uint32_t kManagerMsgJoined65 = 65;

uint64_t ref_of(const World& w, uint32_t idx) { return uint64_t(idx) | uint64_t(w.players[idx].id30) << 32; }
uint32_t add_day(uint32_t d) { return date_from_day_number(day_number(d) + 1); }

Contract* find_mut(ContractStation& s, uint16_t id) {
  for (Contract& c : s.contracts)
    if (c.id == id) return &c;
  return nullptr;
}

// The last round of the negotiation holding contract `id` in any round: tracker list `list` first, then all three (UserClub_AnswerNegotiation's
// search, sub_140F779B0 collecting every round's contract id). The answer works on that round's contract (sub_140ADF6F0), not on `id`
// (session 114 read; a counter's acceptance names the counter through it).
const Round* round_of(const UserDeals& d, size_t list, uint16_t id) {
  auto scan = [&](size_t l) -> const Round* {
    for (const TrackerSlot& s : d.lists[l])
      for (const Negotiation& n : s.negotiations)
        for (const Round& r : n.rounds)
          if (r.contract == id) return &n.rounds.back();
    return nullptr;
  };
  if (const Round* r = scan(list)) return r;
  for (size_t l = 0; l < d.lists.size(); ++l)
    if (const Round* r = scan(l)) return r;
  return nullptr;
}

// SdComponent_PostDeal_B / UserClub_AnswerNegotiation's date: today; + 1 day unless today has event 5 or 8 (sub_141571A90); the next
// window start when the transfer window is closed (Calendar_TransferWindowOpen). Dates use the game's 28-day February (ml/date.h).
uint32_t activation_date(const World& w, uint32_t today, const scout::DayCalendar& cal, std::vector<std::string>& issues) {
  uint32_t d = today;
  if (!day_has_event(w, today, kEventSummerWindowEnd) && !day_has_event(w, today, kEventWinterWindowEnd)) d = add_day(d);
  if (!cal.window_open(today)) {
    if (const std::optional<uint32_t> s = next_window_start(w, today)) d = *s;
    else issues.push_back("activation date: events 3 and 6 missing (Calendar_NextWindowStart); the date was not moved");
  }
  return d;
}

// UserClubTracker_IsOwnProposal (0x140F03280): round kind 1 offered by the user club, or round kind 2 on a TeamContract the user sells.
bool own_proposal(const World& w, const Round& r, const Contract& c) {
  if (r.kind == 1) return c.buyer == w.manager_club;
  return r.kind == 2 && c.kind == kContractTeam && c.subject == w.manager_club;
}

// A player's wage reserved as a pending signing, and the wage commitment moved by the headroom change (both kind-0 and kind-1 use it).
void reserve_wage(World& w, uint32_t player, int32_t wage) {
  const int32_t before = wage_headroom(w);
  pending_signing_add(w, ref_of(w, player), wage);
  add_wage_commitment(w, wage_headroom(w) - before);
}

}  // namespace

// UserFinance_CommitAnswer (0x140EFD220) for the branches command 3 reaches: kind 0 with the user club buying, kind 1 with the user club
// buying and no exchange players (the caller refuses the others first).
void commit_answer(World& w, const Contract& c) {
  if (w.manager_club == 0xFFFFFFFFu || c.buyer != w.manager_club) return;  // no manager's club: no user finance
  if (c.kind == kContractPlayer) {
    const uint32_t p = uint32_t(c.subject);
    const Player& pl = w.players[p];
    if (pl.team0 != w.manager_club || (pl.f14a & 1)) reserve_wage(w, p, c.wage);  // not ours yet, or on loan
    else add_wage_commitment(w, pl.wage - c.wage);                                // already ours: old - new
  } else if (c.kind == kContractTeam) {
    set_last_fee(w, int32_t(0u - uint32_t(c.fee)));
    add_transfer_budget(w, int32_t(0u - uint32_t(c.fee)));
    ledger_append(w, ref_of(w, c.player), c.subject, c.buyer, c.fee, is_invalid_date(c.loan_date) ? 1 : 2, !c.members.empty());
  }
}

namespace {

// The subject player of a contract (PlayerContract: subject; TeamContract: player).
uint32_t player_of(const Contract& c) { return c.kind == kContractPlayer ? uint32_t(c.subject) : c.player; }

// TransferManager_ExecuteDeal_Mode0 (0x140F15770) on one deal's contracts: the move record from the PlayerContract (to = its buyer, wage,
// end) and the TeamContract (from = its seller). Then the user club's 0x10C0015 handlers (deferred: after the moves).
void execute_deal(World& w, const MlTables& t, const std::vector<uint16_t>& ids, DealsReport* r, std::vector<std::string>& issues,
                  pes::competition::Xorshift128* rng) {
  const Contract* pc = nullptr;
  const Contract* tc = nullptr;
  for (uint16_t id : ids)
    if (const Contract* c = find_contract(w.deals.station, id)) (c->kind == kContractPlayer ? pc : tc) = c;
  if (!pc) { issues.push_back("deal execution: no PlayerContract left in the deal; nothing moved"); return; }
  Move m;
  m.player = uint32_t(pc->subject);
  m.from = tc ? tc->subject : w.players[m.player].team0;
  m.to = pc->buyer;
  m.contract_end = pc->end;
  m.wage = pc->wage;
  m.offer_value = pc->offer_value;
  execute_moves(w, t.rating, {m}, issues);
  // The player's pending signing is gone once he has moved (E6, probe 99 saves: the entry the acceptance listed is absent on 7 July 2022,
  // Bernat in the squad; probe 42: the four 1 July 2021 movers' entries likewise). The removing code is not read (probably the 0x10C0015
  // handlers): every entry with his ref is freed here, after the move.
  const uint64_t moved = ref_of(w, m.player);
  for (auto& e : w.finance.pending)
    if (e.ref == moved) e = World::Finance::Pending{};
  if (r) r->station_messages.push_back({kMsgUserMove, m.player});
  if (m.to == w.manager_club) {
    // The SdComponent 0x10C0015 handler runs inside Mode0 (probe 99c: dispatched synchronously from ExecuteDeal_Mode0). Its FUN_140EF3DC0
    // calls MLUser_Player_InitTraining for the joiner: probe 99c, Bernat, 23 Below draws, all through 0x140EF3E3D -> 0x1415305F0 and
    // nothing else drawn in the call. The order against the meter value inside FUN_140EF3DC0 is not read (neither reads the other).
    if (rng) {
      std::string issue;
      training_init(w, m.player, t.season_dev, t.training, *rng, &issue);
      if (!issue.empty()) issues.push_back(issue);
    } else {
      issues.push_back("user join: no generator passed; MLUser_Player_InitTraining (the training entry, Below draws) not run");
    }
    // MLUser_OnPlayerJoins: the squad-meter entry (FUN_140EF3DC0, meter_value), valued on the squad after the move.
    if (const Team* u = w.team_of(m.to); u && std::find(u->roster.begin(), u->roster.end(), m.player) != u->roster.end()) {
      std::vector<bool> icon(w.players.size());
      for (size_t i = 0; i < icon.size() && i < w.dev.size(); ++i) icon[i] = w.dev[i].phase == 0x12;
      w.squad_meter[m.player] = meter_value(w, t, icon, m.player, *u, u->pos);
    }
    if (r) {
      r->manager_messages.push_back({kManagerMsgJoined65, int(m.player)});
      r->manager_messages.push_back({kManagerMsgJoined, int(m.player)});
      r->handle_set_adds.push_back(m.player);
    }
    issues.push_back("user join (0x10C0015): SdComponent held-contract map, manager message 54, the +0x1719B94 scan, sub_140EF5DD0, the "
                     "UserAgent handler and MLUser_OnPlayerJoins' other steps are not ported");
  }
}

}  // namespace

CommandReport run_user_command(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r, pes::competition::Xorshift128* rng) {
  CommandReport rep;
  if (cmd.id == kCmdOfferTransfer || cmd.id == kCmdOfferTransferB || cmd.id == kCmdOfferLoan || cmd.id == kCmdOfferShortLoan) {
    const OfferReport o = run_user_offer(w, t, OfferCommand{cmd.id, cmd.player, cmd.player_id, cmd.buyer, cmd.seller}, r, rng);
    rep.result = o.result == OfferReport::Result::Done ? CommandResult::Done
               : o.result == OfferReport::Result::Unsupported ? CommandResult::Unsupported : CommandResult::Invalid;
    rep.issues = o.issues;
    rep.contracts = o.contracts;
    return rep;
  }
  if (cmd.id != kCmdAcceptPurchase) {
    rep.result = CommandResult::Unsupported;
    rep.issues.push_back("command " + std::to_string(cmd.id) + ": not ported");
    return rep;
  }
  UserDeals& d = w.deals;
  const uint32_t today = w.date;
  // Validation and the unsupported deals, before any change.
  const Round* ra = round_of(d, 0, cmd.contract_a);
  const Round* rb = round_of(d, 0, cmd.contract_b);
  const Contract* a = ra ? find_contract(d.station, ra->contract) : nullptr;
  const Contract* b = rb ? find_contract(d.station, rb->contract) : nullptr;
  if (!a || !b || !ra || !rb || cmd.slot >= d.lists[0].size() || a->kind == b->kind || a->kind > kContractTeam || b->kind > kContractTeam) {
    rep.issues.push_back("accept purchase: unknown contract ids or slot, or not one PlayerContract and one TeamContract");
    return rep;
  }
  const Contract& pc = a->kind == kContractPlayer ? *a : *b;
  const Contract& tc = a->kind == kContractTeam ? *a : *b;
  if (pc.subject >= w.players.size() || tc.player != uint32_t(pc.subject)) {
    rep.issues.push_back("accept purchase: the two contracts are not about the same player");
    return rep;
  }
  auto unsupported = [&](const char* why) { rep.result = CommandResult::Unsupported; rep.issues.push_back(why); return rep; };
  if (!is_invalid_date(tc.loan_date)) return unsupported("accept purchase: a loan (TransferManager_ApplyLoanTerms for the user club not read)");
  if (!tc.members.empty()) return unsupported("accept purchase: exchange players (their move order and wage source not read)");
  if (tc.buyer != w.manager_club) return unsupported("accept purchase: the user club is not the buyer (the seller branch is path U / bids)");
  // PostDeal_B's v105 test (sub_140F592C0 / sub_140F4C130): another registered loan TeamContract for the same player, buyer and seller
  // sends the deal to ExecuteDeal_B (0x10C0009), not read. Its status filter is not read: any status counts here.
  for (const Contract& c : d.station.contracts)
    if (c.id != tc.id && c.kind == kContractTeam && !is_invalid_date(c.loan_date) && c.player == tc.player && c.buyer == tc.buyer &&
        c.subject == tc.subject)
      return unsupported("accept purchase: a registered loan contract for the same clubs (0x10C0009 / ExecuteDeal_B, not read)");

  scout::DayCalendar cal(w, false, rep.issues);
  rep.result = CommandResult::Done;
  // 1-2. UserClub_AnswerNegotiation for contract_a's negotiation, then contract_b's (list 0, no new round), each on its last round's contract.
  for (const Round* round : {ra, rb}) {
    Contract* c = find_mut(d.station, round->contract);
    if (own_proposal(w, *round, *c)) continue;  // the gate skips the answer only; the dispatcher still runs PostDeal_B
    if (c->status != 4) c->status = 3;
    c->status_date = activation_date(w, today, cal, rep.issues);
    commit_answer(w, *c);
  }
  // 3. SdComponent_PostDeal_B (list 0, the slot, date invalid).
  const uint32_t D = activation_date(w, today, cal, rep.issues);
  rep.activation = D;
  rep.issues.push_back("PostDeal_B: the sub_140F21630(.., 6) set (contracts given an invalid date) is not read; treated as empty");
  std::vector<uint16_t> deal;
  TrackerSlot& slot = d.lists[0][cmd.slot];
  for (const Negotiation& n : slot.negotiations) {
    if (n.rounds.empty()) continue;
    if (Contract* c = find_mut(d.station, n.rounds.back().contract)) {
      c->status = 4;
      c->status_date = D;
      deal.push_back(c->id);
    }
  }
  // Other negotiations on the same player: their last-round contract status 2, 0x10C000E each. guess: "same subject" is the player of the
  // negotiation's identity contract, over the three lists (v143's collection is not read in full).
  const uint32_t player = uint32_t(pc.subject);
  for (size_t l = 0; l < d.lists.size(); ++l)
    for (size_t s = 0; s < d.lists[l].size(); ++s) {
      if (l == 0 && s == cmd.slot) continue;
      for (const Negotiation& n : d.lists[l][s].negotiations) {
        const Contract* id = negotiation_identity(d.station, n);
        if (!id || player_of(*id) != player || n.rounds.empty()) continue;
        if (Contract* c = find_mut(d.station, n.rounds.back().contract)) {
          c->status = 2;
          if (r) r->station_messages.push_back({kMsgSlotClosed, id->id});
        }
      }
    }
  if (r) r->station_messages.push_back({kMsgDealList0, deal.empty() ? 0 : deal.front()});
  // PostDeal_B, list 0: the slot subject's offer-table entry is cleared (0x140EF9520; session 107).
  clear_offer_entry(d, player);
  // 4. ContractStation_PostDeal_C keeps the status-4 contracts (all of `deal`). 5. TransferManager_ExecuteDealList, mode 0.
  bool due = false;
  for (uint16_t id : deal)
    if (const Contract* c = find_contract(d.station, id); c && !date_before(today, c->status_date)) due = true;
  if (due) {
    execute_deal(w, t, deal, r, rep.issues, rng);
    rep.executed = true;
  } else if (!deal.empty()) {
    d.queued.push_back(deal);
  }
  return rep;
}

void run_due_user_deals(World& w, const MlTables& t, uint32_t today, DealsReport* r, std::vector<std::string>* issues,
                        pes::competition::Xorshift128* rng) {
  std::vector<std::string> local;
  auto& q = w.deals.queued;
  for (size_t i = 0; i < q.size();) {
    bool live = false, due = false;
    for (uint16_t id : q[i])
      if (const Contract* c = find_contract(w.deals.station, id)) {
        live = true;
        if (!date_before(today, c->status_date)) due = true;
      }
    if (!live) { q.erase(q.begin() + std::ptrdiff_t(i)); continue; }  // dead entries are dropped
    if (!due) { ++i; continue; }
    const std::vector<uint16_t> deal = q[i];
    q.erase(q.begin() + std::ptrdiff_t(i));
    execute_deal(w, t, deal, r, local, rng);
  }
  if (issues) for (auto& s : local) if (std::find(issues->begin(), issues->end(), s) == issues->end()) issues->push_back(s);
}

}  // namespace pes::ml
