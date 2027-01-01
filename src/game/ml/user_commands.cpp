#include "ml/user_commands.h"

#include <algorithm>
#include <array>

#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/rating_course.h"
#include "ml/squad_meter.h"
#include "ml/user_answer.h"
#include "ml/user_offer.h"
#include "ml/user_training.h"
#include "ml/user_renewal.h"
#include "scout/day_calendar.h"
#include "transfer/squad_need.h"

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

// The negotiation screen's note of the manager's own action (0x140CC19D0), posted before the action itself.
void post_action(World& w, uint32_t id, uint32_t player, uint16_t w28, uint16_t w2a = 0) {
  if (player >= w.players.size()) return;
  World::Message m = player_message(w, id, player);
  m.w28 = w28;
  m.w2a = w2a;
  post_message(w, m);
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

// A player who leaves the user club by an agreed deal (sold, or in exchange): a pending entry with his wage by the tracker entry's contract,
// else the record's, which takes his wage out of the headroom's squad sum until he has moved.
void reserve_leaver(World& w, uint32_t player) {
  const Contract* entry = find_entry(w.deals, player);
  reserve_wage(w, player, entry ? entry->wage : w.players[player].wage);
}

}  // namespace

uint16_t counter_rounds(const TrackerSlot& slot, size_t list) {
  size_t rounds = 0;
  for (const Negotiation& n : slot.negotiations) rounds = std::max(rounds, n.rounds.size());
  if (rounds == 0) return 0;
  return uint16_t((list == 1 ? rounds : rounds - 1) / 2);
}

// UserFinance_CommitAnswer (0x140EFD220).
void commit_answer(World& w, const Contract& c) {
  if (w.manager_club == 0xFFFFFFFFu) return;  // no manager's club: no user finance
  if (c.buyer != w.manager_club) {
    // A TeamContract another club offers (A7 path I, 0x140EFD220 lines 204-289): last fee = +fee, budget += fee, a sold player's wage
    // reserved, the ledger entry (ledger_append keeps the selling side). A PlayerContract with another buyer: nothing.
    if (c.kind == kContractTeam) {
      set_last_fee(w, c.fee);
      add_transfer_budget(w, c.fee);
      if (is_invalid_date(c.loan_date)) reserve_leaver(w, c.player);
      ledger_append(w, ref_of(w, c.player), uint32_t(c.subject), c.buyer, c.fee, is_invalid_date(c.loan_date) ? 1 : 2, !c.members.empty());
    }
    return;
  }
  if (c.kind == kContractPlayer) {
    const uint32_t p = uint32_t(c.subject);
    const Player& pl = w.players[p];
    if (pl.team0 != w.manager_club || (pl.f14a & 1)) reserve_wage(w, p, c.wage);  // not ours yet, or on loan
    else add_wage_commitment(w, pl.wage - c.wage);                                // already ours: old - new
  } else if (c.kind == kContractTeam) {
    set_last_fee(w, int32_t(0u - uint32_t(c.fee)));
    add_transfer_budget(w, int32_t(0u - uint32_t(c.fee)));
    for (uint64_t m : c.members) reserve_leaver(w, uint32_t(m));
    ledger_append(w, ref_of(w, c.player), c.subject, c.buyer, c.fee, is_invalid_date(c.loan_date) ? 1 : 2, !c.members.empty());
  }
}

namespace {


// The user club's 0x10C0015 handlers for one executed move.
void after_user_move(World& w, const MlTables& t, const Move& m, uint16_t contract, uint8_t state_before, DealsReport* r,
                     std::vector<std::string>& issues, pes::competition::Xorshift128* rng);

// TransferManager_ExecuteDeal_Mode0 (0x140F15770) on one deal's contracts: a move record per PlayerContract in deal order (to = its buyer,
// wage, end; from = the TeamContract's seller, for an exchange player its buyer). Then the user club's 0x10C0015 handlers (deferred: after
// the moves).
void execute_deal(World& w, const MlTables& t, const std::vector<uint16_t>& ids, DealsReport* r, std::vector<std::string>& issues,
                  pes::competition::Xorshift128* rng) {
  std::vector<const Contract*> pcs;
  const Contract* tc = nullptr;
  for (uint16_t id : ids)
    if (const Contract* c = find_contract(w.deals.station, id)) {
      if (c->kind == kContractPlayer) pcs.push_back(c);
      else tc = c;
    }
  std::vector<Move> moves;
  std::vector<uint16_t> contracts;
  for (const Contract* pc : pcs) {
    Move m;
    m.player = uint32_t(pc->subject);
    m.from = !tc ? w.players[m.player].team0 : team_contract_includes(*tc, pc->subject) ? tc->buyer : uint32_t(tc->subject);
    m.to = pc->buyer;
    m.contract_end = pc->end;
    m.wage = pc->wage;
    m.offer_value = pc->offer_value;
    m.exchanged = tc && team_contract_includes(*tc, pc->subject);
    if (tc && !m.exchanged) m.fee = tc->fee;  // an exchange player's record keeps 0
    moves.push_back(m);
    contracts.push_back(pc->id);
  }
  if (pcs.empty() && tc && !is_invalid_date(tc->loan_date) && tc->player < w.players.size()) {
    // No PlayerContract and the TeamContract's loan date valid: one move record kind 1 (to = buyer, from = seller, the loan end); the
    // contract and the wage stay (probe 102: end and wage unchanged, +0x160 the seller, +0x16C the loan date).
    Move m;
    m.player = tc->player;
    m.from = uint32_t(tc->subject);
    m.to = tc->buyer;
    m.loan = true;
    m.loan_end = tc->loan_date;
    m.fee = tc->fee;
    moves.push_back(m);
    contracts.push_back(kNoContract);
  }
  if (moves.empty()) {
    issues.push_back("deal execution: no PlayerContract left in the deal and no loan; nothing moved");
    return;
  }
  std::vector<uint8_t> states;
  for (const Move& m : moves) states.push_back(uint8_t(w.players[m.player].w13c & 0xF));
  execute_moves(w, t.development.rating, moves, issues);
  for (size_t i = 0; i < moves.size(); ++i) after_user_move(w, t, moves[i], contracts[i], states[i], r, issues, rng);
}

void after_user_move(World& w, const MlTables& t, const Move& m, uint16_t contract, uint8_t state_before, DealsReport* r,
                     std::vector<std::string>& issues, pes::competition::Xorshift128* rng) {
  // The player's pending signing is gone once he has moved (E6, probe 99 saves: the entry the acceptance listed is absent on 7 July 2022,
  // Bernat in the squad; probe 42: the four 1 July 2021 movers' entries likewise). The removing code is not read (probably the 0x10C0015
  // handlers): every entry with his ref is freed here, after the move.
  const uint64_t moved = ref_of(w, m.player);
  for (auto& e : w.finance.pending)
    if (e.ref == moved) e = World::Finance::Pending{};
  if (r) r->station_messages.push_back({kMsgUserMove, m.player});
  // The SdComponent 0x10C0015 handler's held-contract part (A7 I2a-0): the move record carries the deal's PlayerContract (+0x20; a loan
  // record none); type 0 (Mode0 kind 0) or 1 (a loan).
  user_club_move(w, {uint8_t(m.loan ? 1 : 0), m.player, m.from, m.to, contract, m.fee, state_before}, r);
  if (m.from == w.manager_club) {
    if (rng) emergency_signing(w, t, m.player, *rng, issues, r);
    else issues.push_back("user leaver: no generator passed; the emergency signing was not looked at");
  }
  if (m.to == w.manager_club) {
    // The SdComponent 0x10C0015 handler runs inside Mode0 (probe 99c: dispatched synchronously from ExecuteDeal_Mode0). Its FUN_140EF3DC0
    // calls MLUser_Player_InitTraining for the joiner: probe 99c, Bernat, 23 Below draws, all through 0x140EF3E3D -> 0x1415305F0 and
    // nothing else drawn in the call. The order against the meter value inside FUN_140EF3DC0 is not read (neither reads the other).
    if (rng) {
      std::string issue;
      training_init(w, m.player, t.development.season_dev, t.development.training, *rng, &issue);
      start_ratings(w, t.development, m.player);
      if (auto* entry = const_cast<World::TrainingEntry*>(find_training_entry(w, m.player)); entry && state_before == 3) entry->from_youth = true;
      if (!issue.empty()) issues.push_back(issue);
    } else {
      issues.push_back("user join: no generator passed; MLUser_Player_InitTraining (the training entry, Below draws) not run");
    }
    // MLUser_OnPlayerJoins: the squad-meter entry (FUN_140EF3DC0, meter_value), valued on the squad after the move.
    if (const Team* u = w.team_of(m.to); u && std::find(u->roster.begin(), u->roster.end(), m.player) != u->roster.end()) {
      std::vector<bool> icon(w.players.size());
      for (size_t i = 0; i < icon.size() && i < w.dev.size(); ++i) icon[i] = w.dev[i].phase == 0x12;
      w.squad_meter.insert(m.player, meter_value(w, t, icon, m.player, *u, u->tactics.positions()));
    }
    if (r) {
      r->manager_messages.push_back({kManagerMsgJoined65, int(m.player)});
      r->manager_messages.push_back({kManagerMsgJoined, int(m.player)});
      r->handle_set_adds.push_back(m.player);
    }
    issues.push_back("user join (0x10C0015): SdComponent held-contract map, the +0x1719B94 scan, sub_140EF5DD0, the "
                     "UserAgent handler and MLUser_OnPlayerJoins' other steps are not ported");
  }
}

// The station ids of the contracts held by the BuyOutOptions of loan TeamContracts among `ids` (sub_140F21630(contract, .., 6) ->
// held PlayerContract): SdComponent_PostDeal_B's v137 set and ContractStation_PostDeal_C's held list.
std::vector<uint16_t> held_by_loans(const ContractStation& s, const std::vector<uint16_t>& ids) {
  std::vector<uint16_t> held;
  for (uint16_t id : ids)
    if (const Contract* c = find_contract(s, id); c && c->kind == kContractTeam && !is_invalid_date(c->loan_date) && c->buyout &&
                                                  c->buyout->held != kNoContract)
      held.push_back(c->buyout->held);
  return held;
}
bool contains(const std::vector<uint16_t>& v, uint16_t id) { return std::find(v.begin(), v.end(), id) != v.end(); }

// TransferManager_ExecuteDeal_B (0x140F14770) on one buy-out deal: the TeamContract and the PlayerContract of its player give one move
// record kind 3 (ml::execute_buyout); a user-club kind-3 move posts 0x10C0017 (reported). No finance (PostDeal_A committed it).
void execute_deal_b(World& w, const std::vector<uint16_t>& ids, DealsReport* r, std::vector<std::string>& issues) {
  const Contract* tc = nullptr;
  for (uint16_t id : ids)
    if (const Contract* c = find_contract(w.deals.station, id); c && c->kind == kContractTeam) tc = c;
  const Contract* pc = nullptr;
  for (uint16_t id : ids)
    if (const Contract* c = find_contract(w.deals.station, id); c && tc && c->kind == kContractPlayer && uint32_t(c->subject) == tc->player) pc = c;
  if (!tc || !pc || tc->player >= w.players.size()) { issues.push_back("ExecuteDeal_B: no TeamContract with its player's PlayerContract left; nothing moved"); return; }
  if (!tc->members.empty()) { issues.push_back("ExecuteDeal_B: exchange players (kind-0 records) are not covered; nothing moved"); return; }
  execute_buyout(w, BuyoutMove{tc->player, pc->end, pc->wage, pc->offer_value});
  if (tc->buyer == w.manager_club || tc->subject == w.manager_club) {
    if (r) r->station_messages.push_back({kMsgUserBuyout, tc->player});
    // SdComponent_OnMessage17 (A7 I2a-0), the only listener of 0x10C0017 (every handler that names a message of this range read): the held contracts (the kind-3 record: from the seller to the buyer, the buy-out PlayerContract).
    if (w.deals.entries_known) on_buyout_move(w.deals, w.manager_club, {3, tc->player, uint32_t(tc->subject), tc->buyer, pc->id});
  }
}

// SdComponent_PostDeal_B (0x140EF73D0) on slot `index` of list 0, whose contracts are agreed: the deal is dated `date` and executed when that is not
// after today, else queued. `mode1`: as a buy-out (0x10C0009). Returns whether it executed.
bool post_deal_b(World& w, const MlTables& t, size_t index, uint32_t date, bool mode1, DealsReport* r, std::vector<std::string>& issues,
                 pes::competition::Xorshift128* rng) {
  UserDeals& d = w.deals;
  // Every last-round contract of the slot: status 4 with the date; a contract held by a loan's BuyOutOption gets Date_Invalid instead (v137),
  // and ContractStation_PostDeal_C leaves it out of the deal it posts (it stays registered: status 4).
  const TrackerSlot slot = d.lists[0][index];
  std::vector<uint16_t> last, deal;
  for (const Negotiation& n : slot.negotiations)
    if (!n.rounds.empty() && find_contract(d.station, n.rounds.back().contract)) last.push_back(n.rounds.back().contract);
  const std::vector<uint16_t> held = held_by_loans(d.station, last);
  for (uint16_t id : last) {
    Contract* c = find_mut(d.station, id);
    c->status = 4;
    c->status_date = contains(held, id) ? kDateInvalid : date;
    if (!contains(held, id)) deal.push_back(id);
  }
  // PostDeal_B closes (status 2, 0x10C000E each) only negotiations of this same slot (v10 = list a2's slot a3, 0x140EF73D0 line 233):
  // with a loan TeamContract that has no BuyOutOption, the slot's PlayerContract negotiations for that TeamContract's player (v143). No
  // other list or slot is touched (session 128 read; the earlier scan over the three lists was a guess and closed a list-2 renewal in force,
  // FINDINGS "IA2b"). The accept command refuses that case (a loan deal with a PlayerContract no BuyOutOption holds), so nothing closes here.
  if (r) r->station_messages.push_back({mode1 ? kMsgDealList1 : kMsgDealList0, deal.empty() ? 0 : deal.front()});
  // PostDeal_B, list 0: the slot subject's offer-table entry is cleared (0x140EF9520; session 107).
  if (const std::optional<uint32_t> player = slot_subject(d.station, slot)) clear_offer_entry(d, *player);
  // ContractStation_PostDeal_C keeps the status-4 contracts (all of `deal`). TransferManager_ExecuteDealList, mode 0 (or mode 1).
  // The earlier rounds' contracts are unregistered.
  const std::vector<uint16_t> superseded = superseded_contracts(d, slot.negotiations);
  const bool due = !deal.empty() && !date_before(w.date, date);
  if (due) {
    if (mode1) execute_deal_b(w, deal, r, issues);
    else execute_deal(w, t, deal, r, issues, rng);
  } else if (!deal.empty()) {
    (mode1 ? d.queued_b : d.queued).push_back(deal);
  }
  for (uint16_t id : superseded) release_contract(d, id, r);
  return due;
}

// UserClub_ExerciseBuyOutOption (0x140EFDCA0), dispatcher case 0x12. See user_commands.h.
CommandReport run_exercise(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r, pes::competition::Xorshift128* rng) {
  CommandReport rep;
  auto refuse = [&](CommandResult res, const char* why) { rep.result = res; rep.issues.push_back(why); return rep; };
  UserDeals& d = w.deals;
  const uint32_t today = w.date;
  Contract* lt = find_mut(d.station, cmd.contract_a);
  // The game's checks, each returning without change.
  if (!lt) return refuse(CommandResult::Invalid, "exercise: no registered contract with that id");
  if (lt->kind != kContractTeam || w.manager_club == 0xFFFFFFFFu || lt->buyer != w.manager_club || is_invalid_date(lt->loan_date))
    return refuse(CommandResult::Invalid, "exercise: not a loan TeamContract with the user club as buyer");
  const Team* u = detail::manager_team(w);
  if (!u || std::find(u->roster.begin(), u->roster.end(), lt->player) == u->roster.end())
    return refuse(CommandResult::Invalid, "exercise: the player is not in the user team's slot list");
  if (!lt->buyout) return refuse(CommandResult::Invalid, "exercise: the loan holds no BuyOutOption");
  // The port's fail-closed states (see user_commands.h).
  const uint16_t held = lt->buyout->held;
  if (const Contract* h = find_contract(d.station, held); !h || h->kind != kContractPlayer || uint32_t(h->subject) != lt->player)
    return refuse(CommandResult::Unsupported, "exercise: the BuyOutOption's PlayerContract is not registered");
  if (lt->status != 5)
    return refuse(CommandResult::Unsupported, "exercise: the loan contract is not in force yet (the squad entry the game registers after the move is not ported)");
  // The new negotiation is a new contract, so the tracker files its answer in its own slot whatever other slots hold (Negotiation_SameSubject
  // 0x140F77B80 compares the registered contract). Once the seller has agreed the game would run the whole command again; the UI's gate
  // for that is not read.
  if (lt->buyout->byte_10 != 0 && std::any_of(d.station.contracts.begin(), d.station.contracts.end(), [&](const Contract& c) {
        return c.kind == kContractTeam && c.buyer == lt->buyer && c.subject == lt->subject && c.player == lt->player &&
               is_invalid_date(c.loan_date) && c.status >= 3 && c.status <= 5;
      }))
    return refuse(CommandResult::Unsupported, "exercise: the buy-out is agreed already");
  if (!rng) return refuse(CommandResult::Unsupported, "exercise: the seller's synchronous answer needs the day's generator (none is drawn when the guard applies)");
  if (!answer_round_deadline(w, today)) return refuse(CommandResult::Unsupported, "exercise: the answer's round date needs events 5 and 8 (not held)");

  rep.result = CommandResult::Done;
  lt->buyout->byte_10 = 1;  // BuyOutOption_SetExercised (0x140F79190), called before the flag test (probe 102)
  const Contract anchor = *lt;  // the exercise negotiation's +24 contract (a copy: registering moves the station's storage)
  Contract n;
  n.kind = kContractTeam;
  n.buyer = lt->buyer;
  n.subject = lt->subject;
  n.player = lt->player;
  n.fee = n.fee_first = lt->buyout->value;
  const uint16_t nid = register_contract(d.station, n, 1);
  if (nid == kNoContract) { rep.issues.push_back("exercise: the station's u16 ids are exhausted (the flag stays set)"); return rep; }
  rep.contracts.push_back(nid);
  const Negotiation a{{Round{nid, 1, today, today}}};
  d.lists[0].push_back(TrackerSlot{{a, Negotiation{{Round{held, 1, today, today}}}}});  // sub_140F0F790 on list 0
  if (r) r->station_messages.push_back({kMsgOfferRound, nid});  // 0x10C0005 with the new TeamContract's negotiation only
  deliver_negotiation(w, t, a, today, rng, r, &rep.issues, &anchor);
  if (const Contract* c = find_contract(d.station, nid); !c || c->status != 3) {
    rep.issues.push_back("exercise: the seller's agent did not accept; nothing else changes (the flag, the contract and the slot stay)");
    return rep;
  }
  // SdComponent_PostDeal_A (0x140EF6FE0, a3 invalid): the PostDeal_B date; each negotiation's last-round contract: status 4, the date,
  // UserFinance_CommitAnswer (TeamContract: last fee, budget, ledger kind 1; PlayerContract: the loaned player's wage reserved).
  scout::DayCalendar cal(w, false, rep.issues);
  const uint32_t D = activation_date(w, today, cal, rep.issues);
  rep.activation = D;
  std::vector<uint16_t> deal;
  for (const Negotiation& ng : d.lists[0].back().negotiations) {
    if (ng.rounds.empty()) continue;
    if (Contract* c = find_mut(d.station, ng.rounds.back().contract)) {
      c->status = 4;
      c->status_date = D;
      commit_answer(w, *c);
      deal.push_back(c->id);
    }
  }
  if (r) r->station_messages.push_back({kMsgDealList1, deal.empty() ? kNoContract : deal.front()});
  // ContractStation_PostDeal_A keeps the status-4 contracts (all of `deal`); TransferManager_ExecuteDealList mode 1.
  const std::vector<uint16_t> superseded = superseded_contracts(d, d.lists[0].back().negotiations);
  bool due = false;
  for (uint16_t id : deal)
    if (const Contract* c = find_contract(d.station, id); c && !date_before(today, c->status_date)) due = true;
  if (due) {
    execute_deal_b(w, deal, r, rep.issues);
    rep.executed = true;
  } else if (!deal.empty()) {
    d.queued_b.push_back(deal);
  }
  for (uint16_t id : superseded) release_contract(d, id, r);
  return rep;
}

}  // namespace

// ComAgent_ProcessDeal (0x140F92090; PS4 0x122A210) for the agent's list-4 group of `contract`, then ComAgent_PostDeal_B (0x140F92850) and
// TransferManager_ExecuteDealList mode 0 (A7 I3b, docs/a7-path-i3b-criteria-2026-12-20.md reading 9; static, probable; probe 104: the
// group complete at the accept). Every negotiation the port posts to list 4 has word +0 == 0 (FlushDeals), so PostDeal_B is the branch.
// Returns false (nothing changed, the caller marks the boundary) for what the port does not cover; true otherwise, executed or not.
static bool agent_process_deal(World& w, const MlTables& t, uint16_t contract, uint32_t today, DealsReport* r, std::vector<std::string>& issues,
                        pes::competition::Xorshift128* rng) {
  UserDeals& d = w.deals;
  const std::optional<std::vector<uint16_t>> parts = agent_group_last_contracts(d, contract);
  if (!parts) {
    issues.push_back("agent ProcessDeal: the answered negotiation is not in the agent's list 4 (its group is unknown); not run");
    return false;
  }
  // EvaluateNegotiation's collection: every live last contract must be at status 3, else ProcessDeal does nothing.
  for (uint16_t id : *parts)
    if (find_contract(d.station, id)->status != 3) return true;
  for (uint16_t id : *parts) {
    const Contract* c = find_contract(d.station, id);
    if (c->buyout || !c->members.empty()) {
      issues.push_back("agent ProcessDeal: a BuyOut option (0x10C0009) or exchange players in the deal are not read; not run");
      return false;
    }
  }
  // PostDeal_B: the deal date is the TeamContract's status date when valid (the user's activation date), else today; every part status 4
  // with that date; 0x10C0007 to the station.
  uint32_t date = kDateInvalid;
  for (uint16_t id : *parts)
    if (const Contract* c = find_contract(d.station, id); c->kind == kContractTeam && !is_invalid_date(c->status_date)) date = c->status_date;
  if (is_invalid_date(date)) date = today;
  for (uint16_t id : *parts) {
    Contract* c = find_mut(d.station, id);
    c->status = 4;
    c->status_date = date;
  }
  if (r) r->station_messages.push_back({kMsgDealList0, parts->empty() ? kNoContract : parts->front()});
  std::vector<Negotiation> posted;  // the message: the group's negotiations with all their rounds
  for (const UserDeals::Posted& p : d.agent_posted)
    if (!p.negotiation.rounds.empty() && contains(*parts, p.negotiation.rounds.back().contract)) posted.push_back(p.negotiation);
  const std::vector<uint16_t> superseded = superseded_contracts(d, posted);
  // ExecuteDealList, mode 0: Mode0 now when dated today or earlier, else the mode-0 queue (probe 104: accepted 29/8, executed 30/8).
  if (!date_before(today, date)) execute_deal(w, t, *parts, r, issues, rng);
  else if (!parts->empty()) d.queued.push_back(*parts);
  for (uint16_t id : superseded) release_contract(d, id, r);
  // ProcessDeal: each posted negotiation purged from the agent's lists.
  for (uint16_t id : *parts) agent_purge(d, id);
  return true;
}

// Dispatcher case 2 (A7 path I, UI 0x140CC37C0): UserClub_AnswerNegotiation(id, list 1, a4 1) for contract_a, then contract_b. An id that
// is not the contract of a round in a list-1 slot is skipped (the game's search finds nothing); none found: Invalid, nothing changes.
// shortcut: the game's search goes on into lists 0..2; the UI passes list-1 ids only, upgrade if another caller appears. Per answer, on the negotiation's last round: the IsOwnProposal gate, status 3 unless 4, the activation date,
// UserFinance_CommitAnswer, then the round {same contract, kind 2, today, today + 1} and 0x10C0005 when the sale object exists. The CPU
// agent's handling of that round (A7 I3b): RunDealStep -> ProcessDeal (agent_process_deal); executes once the group is agreed.
static CommandReport run_accept_offer(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r,
                                      pes::competition::Xorshift128* rng) {
  CommandReport rep;
  UserDeals& d = w.deals;
  const uint32_t today = w.date;
  auto in_list1 = [&](uint16_t id) -> Negotiation* {
    for (TrackerSlot& s : d.lists[1])
      for (Negotiation& n : s.negotiations)
        for (const Round& rd : n.rounds)
          if (rd.contract == id && !n.rounds.empty() && find_contract(d.station, n.rounds.back().contract)) return &n;
    return nullptr;
  };
  std::vector<Negotiation*> ns;
  for (uint16_t id : {cmd.contract_a, cmd.contract_b}) {
    if (id == kNoContract) continue;
    if (Negotiation* n = in_list1(id)) ns.push_back(n);  // not found: AnswerNegotiation changes nothing for that id
  }
  if (ns.empty()) { rep.issues.push_back("accept offer: no contract id in a list-1 slot"); return rep; }
  for (const TrackerSlot& s : d.lists[1]) {
    if (std::none_of(s.negotiations.begin(), s.negotiations.end(), [&](const Negotiation& n) { return &n == ns.front(); })) continue;
    for (const Negotiation& n : s.negotiations) {
      const Contract* c = n.rounds.empty() ? nullptr : find_contract(d.station, n.rounds.back().contract);
      if (!c || c->kind != kContractTeam || c->player >= w.players.size()) continue;
      const int32_t value = record_value(w, t.development.rating, c->player);
      post_action(w, msg::kSaleAccepted, c->player, counter_rounds(s, 1), uint16_t(value > 0 ? int(float(c->fee_first) / float(value) * 100.0f) : 0));
      break;
    }
    break;
  }
  scout::DayCalendar cal(w, false, rep.issues);
  rep.result = CommandResult::Done;
  for (Negotiation* n : ns) {
    const Round last = n->rounds.back();
    Contract* c = find_mut(d.station, last.contract);
    if (own_proposal(w, last, *c)) continue;
    if (c->status != 4) c->status = 3;
    c->status_date = activation_date(w, today, cal, rep.issues);
    rep.activation = c->status_date;
    commit_answer(w, *c);
    if (!sale_object_present(w)) continue;  // AnswerNegotiation's a4 branch needs the PlayerSearch sale object
    n->rounds.push_back(Round{last.contract, uint8_t(last.kind == 1 ? 2 : 1), today, date_from_day_number(day_number(today) + 1)});
    if (r) r->station_messages.push_back({kMsgOfferRound, last.contract});
    agent_store(d, *n);  // the user's counter or the club's: its contract is the last one now
    // 0x10C0005 -> ComAgent_RunDealStep (round kind 2, status 3; no collected status-2 negotiation of another subject: every part of an
    // incoming offer is at status 1 or 3) -> ComAgent_ProcessDeal (A7 I3b).
    if (!agent_process_deal(w, t, last.contract, today, r, rep.issues, rng) && !d.first_unsupported.set())
      d.first_unsupported = {today, last.contract};
  }
  return rep;
}

std::optional<Contract> renewal_draft(const World& w, const MlTables& t, uint32_t player) {
  const Team* user = w.user_team();
  const Contract* entry = find_entry(w.deals, player);
  if (!user || !entry) return std::nullopt;
  std::array<bool, 4> kept{};   // the kinds of bonus his contract has now
  for (size_t k = 0; k < kept.size(); ++k) kept[k] = entry->options[k] != 0;
  pes::competition::Xorshift128 none;   // not drawn from on this path
  const std::optional<RenewalOffer> offer = create_renewal(w, t.development, *user, player, w.date, &kept, none);
  if (!offer) return std::nullopt;
  Contract c;
  c.kind = kContractPlayer;
  c.subject = player;
  c.buyer = w.manager_club;
  c.end = offer->end;
  c.wage = offer->wage;
  c.options = offer->options;
  // Payload +0x10, the release fee (0x140EFFCD0 lines 197-218): the entry's value above 0 -> the larger of it and the offer value.
  if (entry->offer_value > 0) c.offer_value = std::max(offer_value(w, t, player, user->handle), entry->offer_value);
  return c;
}

// Dispatcher case 0x14 (session 143): UserClubTracker_CreateRenewalContract (0x140EFFCD0, a3 = 0) and the commit 0x140F0B060 with 0.
static CommandReport run_renewal_offer(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r, pes::competition::Xorshift128* rng) {
  CommandReport rep;
  auto refuse = [&](CommandResult res, std::string why) { rep.result = res; rep.issues.push_back(std::move(why)); return rep; };
  const Team* user = w.user_team();
  const uint32_t p = cmd.player;
  if (!user || p >= w.players.size() || p >= w.dev.size() || w.players[p].team0 != w.manager_club)
    return refuse(CommandResult::Invalid, "renewal: not a player of the user club");
  // A player with a list-2 negotiation: after his refusal the menu offers no new renewal (probe 110); after a counter the next offer is
  // the re-offer (run_user_reoffer, list 2); a second first offer is not read.
  for (const TrackerSlot& slot : w.deals.lists[2])
    if (const std::optional<uint32_t> s = slot_subject(w.deals.station, slot); s && *s == p) {
      for (const Negotiation& n : slot.negotiations)
        if (const Contract* c = n.rounds.empty() ? nullptr : find_contract(w.deals.station, n.rounds.back().contract); c && c->status == 2)
          return refuse(CommandResult::Invalid, "renewal: the player refused a renewal (talks broken off: no new offer, probe 110)");
      return refuse(CommandResult::Unsupported, "renewal: the player already has a renewal negotiation (after a counter: the re-offer, list 2)");
    }
  if (!w.deals.entries_known)
    return refuse(CommandResult::Unsupported, "renewal: the tracker entries are not known (the creator needs the player's entry)");
  const Contract* entry = find_entry(w.deals, p);
  if (!entry) return refuse(CommandResult::Invalid, "renewal: the player has no tracker entry (the creator returns)");
  if (!rng) return refuse(CommandResult::Unsupported, "renewal: no generator given (the player's answer may draw)");
  if ((cmd.wage && *cmd.wage <= 0) || (cmd.offer_value && *cmd.offer_value < 0) || (cmd.options && std::any_of(cmd.options->begin(), cmd.options->end(), [](int32_t v) { return v < 0; })))
    return refuse(CommandResult::Invalid, "renewal: the wage must be positive, the release fee and the option values not negative");
  std::optional<Contract> c = renewal_draft(w, t, p);
  if (!c) return refuse(CommandResult::Unsupported, "renewal: the creator's end date needs event 5 and the season month (not held)");
  scout::DayCalendar cal(w, false, rep.issues);
  const std::optional<uint32_t> deadline = offer_round_deadline(w, cal, w.date, rep.issues);
  if (!deadline) return refuse(CommandResult::Unsupported, "renewal: the round deadline is not computable");
  // The submit's option prune removes every option the creator made (status byte +2 clear; U2e criteria 2.6, as for the automatic request); the options the user
  // sets stay (the offer screen's commit sets the byte, 0x140B9DA20).
  c->options = {};
  set_player_terms(*c, cmd);
  const uint16_t id = register_contract(w.deals.station, std::move(*c), 1);
  if (id == kNoContract) return refuse(CommandResult::Unsupported, "renewal: the station's u16 ids are exhausted");
  const Negotiation n{{Round{id, 1, w.date, *deadline}}};
  w.deals.lists[2].push_back(TrackerSlot{{n}});
  if (r) r->station_messages.push_back({kMsgOfferRound, id});
  rep.contracts.push_back(id);
  rep.result = CommandResult::Done;
  deliver_negotiation(w, t, n, w.date, rng, r, &rep.issues);
  return rep;
}

// Dispatcher case 4: UserClub_AnswerNegotiation(contract_a, list 2) and SdComponent_PostDeal_B(2, slot) on the negotiation whose last round
// (kind 2: the player's answer or counter) holds contract_a.
static CommandReport run_accept_renewal(World& w, const UserCommand& cmd, DealsReport* r) {
  CommandReport rep;
  const TrackerSlot* found = nullptr;
  for (const TrackerSlot& slot : w.deals.lists[2])
    for (const Negotiation& n : slot.negotiations)
      if (!n.rounds.empty() && n.rounds.back().contract == cmd.contract_a && n.rounds.back().kind == 2) found = &slot;
  const Contract* c = found ? find_contract(w.deals.station, cmd.contract_a) : nullptr;
  if (!c || c->status == 2 || c->status == 4 || c->status == 5) {
    rep.issues.push_back("accept renewal: contract_a is not the answered last round of a list-2 negotiation");
    return rep;
  }
  if (!renewal_acceptable(w, cmd.contract_a)) {
    rep.issues.push_back("accept renewal: not a registered PlayerContract of a player with a tracker entry");
    return rep;
  }
  post_action(w, msg::kRenewalAccepted, uint32_t(c->subject), counter_rounds(*found, 2));
  accept_renewal_contract(w, cmd.contract_a, w.date, r, &rep.issues);
  rep.result = CommandResult::Done;
  rep.activation = w.date;
  rep.executed = true;
  return rep;
}

CommandReport end_negotiations(World& w, size_t list, size_t index, DealsReport* r) {
  CommandReport rep;
  if (list < w.deals.lists.size() && index < w.deals.lists[list].size())
    if (const std::optional<uint32_t> p = slot_subject(w.deals.station, w.deals.lists[list][index])) post_action(w, msg::kTalksEndedByUser, *p, uint16_t(list));
  if (!close_slot(w.deals, list, index, false, w.date, r)) {
    rep.issues.push_back("end negotiations: no such tracker slot");
    return rep;
  }
  rep.result = CommandResult::Done;
  return rep;
}

CommandReport withdraw_new_terms(World& w, size_t list, size_t index, DealsReport* r) {
  CommandReport rep;
  if (list >= w.deals.lists.size() || index >= w.deals.lists[list].size()) {
    rep.issues.push_back("withdraw new terms: no such tracker slot");
    return rep;
  }
  const std::vector<Negotiation> held = w.deals.lists[list][index].negotiations;
  std::vector<Negotiation> own;
  bool first_offers = true;
  for (const Negotiation& n : held) {
    if (n.rounds.empty()) continue;
    const Contract* c = find_contract(w.deals.station, n.rounds.back().contract);
    const bool mine = c && own_proposal(w, n.rounds.back(), *c);
    if (mine) own.push_back(n);
    if (!mine || n.rounds.size() > 1) first_offers = false;
  }
  if (first_offers) {
    close_slot(w.deals, list, index, true, w.date, r);
    std::erase_if(w.deals.lists[list], [](const TrackerSlot& s) { return s.negotiations.empty(); });
  } else for (const Negotiation& n : own) withdraw_last_round(w.deals, n, r);
  rep.result = CommandResult::Done;
  return rep;
}

void rule_out_renewal(World& w, uint32_t player) {
  w.deals.entry_state[player] = kEntryNoRenewal;
  w.players[player].f14a &= ~6u;
}

CommandReport refuse_renewal(World& w, size_t index, DealsReport* r) {
  const std::optional<uint32_t> p = index < w.deals.lists[2].size() ? slot_subject(w.deals.station, w.deals.lists[2][index]) : std::nullopt;
  if (p && *p < w.players.size()) rule_out_renewal(w, *p);
  return end_negotiations(w, 2, index, r);
}

CommandReport set_player_listing(World& w, uint32_t player, const PlayerListing& boxes) {
  CommandReport rep;
  if (!w.user_team() || player >= w.players.size() || w.players[player].team0 != w.manager_club) {
    rep.issues.push_back("player listing: not a player of the user club");
    return rep;
  }
  uint32_t& f = w.players[player].f14a;
  f = (f & ~6u) | (boxes.refuse_all ? 0u : uint32_t(boxes.transfer) << 1 | uint32_t(boxes.loan) << 2);
  if (const uint8_t policy = boxes.refuse_all ? kRefuseOffers : boxes.above_value ? kOffersAboveValue : 0) w.deals.offer_policy[player] = policy;
  else w.deals.offer_policy.erase(player);
  if (f & 2) post_message(w, player_message(w, msg::kTransferListed, player));
  rep.result = CommandResult::Done;
  return rep;
}

namespace {

// UserClub_SignAtOnce (0x140F034D0): the game writes the offer itself, the agent agrees without a draw, and the deal is posted for `date`.
bool sign_at_once(World& w, const MlTables& t, uint32_t player, uint32_t date, pes::competition::Xorshift128& rng, std::vector<std::string>& issues, DealsReport* r) {
  OfferCommand offer;
  offer.id = kCmdOfferTransfer;
  offer.player = player;
  offer.player_id = w.players[player].id30;
  offer.buyer = w.manager_club;
  offer.seller = w.players[player].team0;
  offer.emergency = true;
  const OfferReport made = run_user_offer(w, t, offer, r, &rng);
  issues.insert(issues.end(), made.issues.begin(), made.issues.end());
  // The last slot that holds the contract; every part agreed.
  std::vector<TrackerSlot>& slots = w.deals.lists[0];
  std::optional<size_t> at;
  if (made.result == OfferReport::Result::Done && !made.contracts.empty())
    for (size_t i = 0; i < slots.size(); ++i)
      for (const Negotiation& n : slots[i].negotiations)
        if (!n.rounds.empty() && n.rounds.back().contract == made.contracts.back()) at = i;
  if (!at || !std::all_of(slots[*at].negotiations.begin(), slots[*at].negotiations.end(), [&](const Negotiation& n) {
        const Contract* c = n.rounds.empty() ? nullptr : find_contract(w.deals.station, n.rounds.back().contract);
        return c && (c->status == 3 || c->status == 4);
      }))
    return false;
  for (const Negotiation& n : slots[*at].negotiations) commit_answer(w, *find_contract(w.deals.station, n.rounds.back().contract));
  return post_deal_b(w, t, *at, date, false, r, issues, &rng) || date != w.date;   // a later day's deal waits in the queue
}

}  // namespace

CommandReport run_user_command(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r, pes::competition::Xorshift128* rng) {
  CommandReport rep;
  if (cmd.id == kCmdSignYouth) {
    if (cmd.player >= w.players.size() || !in_youth_pool(w.players[cmd.player]) || !w.user_team()) { rep.issues.push_back("sign: not a player of the youth team"); return rep; }
    if (!rng) { rep.result = CommandResult::Unsupported; rep.issues.push_back("sign: no generator"); return rep; }
    // The day after, on a window's last day the same day (0x140F03D5E); whether a window is open is not asked.
    rep.activation = day_has_event(w, w.date, kEventSummerWindowEnd) || day_has_event(w, w.date, kEventWinterWindowEnd) ? w.date : add_day(w.date);
    if (sign_at_once(w, t, cmd.player, rep.activation, *rng, rep.issues, r)) rep.result = CommandResult::Done;
    rep.executed = rep.activation == w.date;
    return rep;
  }
  if (cmd.id == kCmdRelease) {
    const Team* own = w.user_team();
    if (!own || std::find(own->roster.begin(), own->roster.end(), cmd.player) == own->roster.end() || on_loan(w.players[cmd.player])) {
      rep.issues.push_back("release: not a player under contract with your club");
      return rep;
    }
    book_severance(w, cmd.player);
    player_released(w, cmd.player, size_t(own - w.teams.data()), t.development.rating);
    rep.activation = w.date;
    rep.executed = true;
    rep.result = CommandResult::Done;
    return rep;
  }
  if (cmd.id == kCmdOfferTransfer || cmd.id == kCmdOfferTransferB || cmd.id == kCmdOfferLoan || cmd.id == kCmdOfferShortLoan) {
    const OfferReport o = run_user_offer(w, t, {cmd, cmd.id, cmd.player, cmd.player_id, cmd.buyer, cmd.seller}, r, rng);
    rep.result = o.result == OfferReport::Result::Done ? CommandResult::Done
               : o.result == OfferReport::Result::Unsupported ? CommandResult::Unsupported : CommandResult::Invalid;
    rep.issues = o.issues;
    rep.contracts = o.contracts;
    return rep;
  }
  if (cmd.id == kCmdRenewalOffer) return run_renewal_offer(w, t, cmd, r, rng);
  if (cmd.id == kCmdAcceptRenewal) return run_accept_renewal(w, cmd, r);
  if (cmd.id == kCmdExerciseBuyOut) return run_exercise(w, t, cmd, r, rng);
  if (cmd.id == kCmdAcceptOffer) return run_accept_offer(w, t, cmd, r, rng);
  if (cmd.id != kCmdAcceptPurchase) {
    rep.result = CommandResult::Unsupported;
    rep.issues.push_back("command " + std::to_string(cmd.id) + ": not ported");
    return rep;
  }
  UserDeals& d = w.deals;
  const uint32_t today = w.date;
  // Validation and the unsupported deals, before any change. contract_b = kNoContract: UI_ConfirmUserPurchase's form for a loan (the
  // PlayerContract is not answered when the TeamContract has a loan date; 0x140CC30D0).
  const Round* ra = round_of(d, 0, cmd.contract_a);
  const Round* rb = cmd.contract_b == kNoContract ? nullptr : round_of(d, 0, cmd.contract_b);
  const Contract* a = ra ? find_contract(d.station, ra->contract) : nullptr;
  const Contract* b = rb ? find_contract(d.station, rb->contract) : nullptr;
  const bool loan_form = cmd.contract_b == kNoContract;
  if (!a || cmd.slot >= d.lists[0].size() || a->kind > kContractTeam ||
      (loan_form ? a->kind != kContractTeam || is_invalid_date(a->loan_date)
                 : !b || a->kind == b->kind || b->kind > kContractTeam)) {
    rep.issues.push_back("accept purchase: unknown contract ids or slot, or not one PlayerContract and one TeamContract (or one loan TeamContract)");
    return rep;
  }
  const Contract* pcp = loan_form ? nullptr : a->kind == kContractPlayer ? a : b;
  const Contract& tc = a->kind == kContractTeam ? *a : *b;
  if (tc.player >= w.players.size() || (pcp && tc.player != uint32_t(pcp->subject))) {
    rep.issues.push_back("accept purchase: the two contracts are not about the same player");
    return rep;
  }
  auto unsupported = [&](const char* why) { rep.result = CommandResult::Unsupported; rep.issues.push_back(why); return rep; };
  for (uint64_t m : tc.members)
    if (!exchange_negotiation(d, m, uint32_t(tc.subject)))
      return unsupported("accept purchase: the exchange player's contract with the seller is not on the agent's list");
  if (tc.buyer != w.manager_club) return unsupported("accept purchase: the user club is not the buyer (the seller branch is path U / bids)");
  std::vector<uint16_t> last;  // the slot's last-round contracts (PostDeal_B's status loop)
  for (const Negotiation& n : d.lists[0][cmd.slot].negotiations)
    if (!n.rounds.empty() && find_contract(d.station, n.rounds.back().contract)) last.push_back(n.rounds.back().contract);
  const std::vector<uint16_t> held = held_by_loans(d.station, last);
  bool mode1 = false;  // PostDeal_B's v105: the deal goes to TransferManager as 0x10C0009 (mode 1, ExecuteDeal_B) instead of 0x10C0007
  if (!is_invalid_date(tc.loan_date)) {
    // Mode0 with a PlayerContract and a loan TeamContract (a PlayerContract that no BuyOutOption holds) is not read.
    for (uint16_t id : last)
      if (const Contract* c = find_contract(d.station, id); c && c->kind == kContractPlayer && !contains(held, id))
        return unsupported("accept purchase: a loan deal with a PlayerContract no BuyOutOption holds (Mode0's loan record with a contract, not read)");
  } else {
    // PostDeal_B's v105 test (0x140EF73D0, session 133 read): for a TeamContract without a loan date, ContractStation_FindLoanContract
    // (0x140F592C0 -> 0x140F4C130; no status key, so any status) finds another registered loan TeamContract for the same player, buyer and
    // seller, and the deal is posted as 0x10C0009 instead of 0x10C0007 (everything else in PostDeal_B unchanged). ExecuteDeal_B then makes
    // the TeamContract's player a kind-3 move from his PlayerContract (0x140F14770 LABEL_93: the loaned player bought by the club that
    // holds him), the path the buy-out exercise uses. probable (static).
    for (const Contract& c : d.station.contracts)
      if (c.id != tc.id && c.kind == kContractTeam && !is_invalid_date(c.loan_date) && c.player == tc.player && c.buyer == tc.buyer &&
          c.subject == tc.subject)
        mode1 = true;
    if (mode1 && !tc.members.empty()) return unsupported("accept purchase: a borrowed player bought with an exchange player (ExecuteDeal_B's kind-0 records)");
  }

  // PostDeal_B's status loop (0x140EF73D0, the second walk of the slot): a last-round contract whose status is neither 3 nor 4 makes it
  // return without changing anything, after the answers have already been committed. That partial outcome is not ported: refuse first.
  for (const Negotiation& n : d.lists[0][cmd.slot].negotiations) {
    if (n.rounds.empty()) continue;
    const Contract* c = find_contract(d.station, n.rounds.back().contract);
    if (!c) continue;
    uint8_t st = c->status;
    for (const Round* round : {ra, rb})
      if (round && round->contract == c->id && !own_proposal(w, *round, *c) && st != 4) st = 3;
    if (st != 3 && st != 4)
      return unsupported("accept purchase: a slot contract not agreed (PostDeal_B returns after the answers without its effects, not ported)");
  }

  post_action(w, msg::kPurchaseAccepted, tc.player, counter_rounds(d.lists[0][cmd.slot], 0));
  scout::DayCalendar cal(w, false, rep.issues);
  rep.result = CommandResult::Done;
  // 1-2. UserClub_AnswerNegotiation for contract_a's negotiation, then contract_b's (list 0, no new round), each on its last round's contract.
  for (const Round* round : {ra, rb}) {
    if (!round) continue;  // the loan form: one answer
    Contract* c = find_mut(d.station, round->contract);
    if (own_proposal(w, *round, *c)) continue;  // the gate skips the answer only; the dispatcher still runs PostDeal_B
    if (c->status != 4) c->status = 3;
    c->status_date = activation_date(w, today, cal, rep.issues);
    commit_answer(w, *c);
  }
  // 3. SdComponent_PostDeal_B (list 0, the slot, date invalid). With exchange players it posts 0x10C0012 first: the agent adds their contracts'
  // negotiations to the slot (ComAgent_OnMessage_10C0012 0x140F91210).
  for (uint64_t m : tc.members) {
    std::vector<Negotiation>& ns = d.lists[0][cmd.slot].negotiations;
    const Negotiation& x = *exchange_negotiation(d, m, uint32_t(tc.subject));
    if (std::none_of(ns.begin(), ns.end(), [&](const Negotiation& n) { return !n.rounds.empty() && n.rounds.back().contract == x.rounds.back().contract; }))
      ns.push_back(x);
  }
  rep.activation = activation_date(w, today, cal, rep.issues);
  rep.executed = post_deal_b(w, t, cmd.slot, rep.activation, mode1, r, rep.issues, rng);
  return rep;
}

std::optional<uint32_t> emergency_signing(World& w, const MlTables& t, uint32_t leaver, pes::competition::Xorshift128& rng,
                                          std::vector<std::string>& issues, DealsReport* r) {
  const Team* club = w.user_team();
  if (!club || club->roster.size() >= 40) return std::nullopt;
  if (std::count_if(club->roster.begin(), club->roster.end(), [&](uint32_t p) { return !on_loan(w.players[p]); }) >= 11) return std::nullopt;
  const auto group = [&](uint32_t p) { return pes::transfer::pos_group(w.dev[p].f[0]); };
  std::optional<uint32_t> best;
  int rating = 0;
  for (uint32_t state : {3u, 2u}) {
    if (best) break;
    for (uint32_t p = 0; p < w.players.size(); ++p) {
      const Player& pl = w.players[p];
      if (!pl.id30 || (pl.w13c & 0xF) != state || (pl.w13c & 0x30) || group(p) != group(leaver)) continue;
      const int v = offer_rating13(w, t.development, p);
      if (v <= rating || negotiation_alive(w, 0, p)) continue;
      best = p;
      rating = v;
    }
  }
  const uint32_t handle = club->handle;
  bool signed_on = false;
  if (best) {
    signed_on = sign_at_once(w, t, *best, w.date, rng, issues, r);
    const uint64_t ref = player_message(w, msg::kPlayerJoined, *best).a;
    for (World::Message& m : w.messages)
      if ((m.id == msg::kPlayerJoined || m.id == msg::kNewSigning) && m.a == ref) message_clear(m);
  }
  if (std::none_of(w.messages.begin(), w.messages.end(), [](const World::Message& m) { return m.id == msg::kEmergencySigning; })) {
    World::Message m = new_message(msg::kEmergencySigning);
    m.team = handle;
    post_message(w, m);
  }
  return signed_on ? best : std::nullopt;
}

void run_due_user_deals(World& w, const MlTables& t, uint32_t today, DealsReport* r, std::vector<std::string>* issues,
                        pes::competition::Xorshift128* rng) {
  std::vector<std::string> local;
  for (const bool mode1 : {false, true}) {  // the mode-0 list, then the mode-1 list (0x140F17160)
    auto& q = mode1 ? w.deals.queued_b : w.deals.queued;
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
      if (mode1) execute_deal_b(w, deal, r, local);
      else execute_deal(w, t, deal, r, local, rng);
    }
  }
  if (issues) for (auto& s : local) if (std::find(issues->begin(), issues->end(), s) == issues->end()) issues->push_back(s);
}


bool player_not_loan_bound(const World& w, uint32_t player) {
  const Team* ut = w.user_team();
  if (player >= w.players.size()) return false;
  if (!ut || w.players[player].team0 != ut->handle) return !on_loan(w.players[player]);
  const std::vector<uint16_t>* deal = queued_deal_of(w.deals, player);
  if (!deal) return false;
  for (uint16_t id : *deal)
    if (const Contract* c = find_contract(w.deals.station, id); c && c->kind != kContractPlayer) return is_invalid_date(c->loan_date);  // vtable +0x50 != 0
  return true;
}

void sweep_wake_date(World& w, const scout::DayCalendar& cal, std::vector<std::string>* issues) {
  const uint32_t today = w.date;
  if (!cal.window_open(today)) return;
  uint32_t v = date_from_day_number(day_number(today) + 365);
  const ContractStation& s = w.deals.station;
  for (size_t list = 0; list < w.deals.lists.size(); ++list) {
    const uint8_t kind = list == 1 ? 2 : 1;
    for (const TrackerSlot& slot : w.deals.lists[list])
      for (const Negotiation& n : slot.negotiations) {
        if (n.rounds.empty()) continue;  // 0x140ADF6F0's empty round: kind 0
        const Round& r = n.rounds.back();
        const Contract* c = find_contract(s, r.contract);
        if (c && c->status == 4) continue;
        if (list == 2) {
          if (!c) {
            if (issues) issues->push_back("wake date: a list-2 round whose contract is gone (sub_140EE9050 on SquadRef_Invalid not read); round not taken");
            continue;
          }
          if (player_not_loan_bound(w, contract_player(*c))) continue;
        }
        if (r.kind == kind && date_before(today, r.date_b) && date_before(r.date_b, v)) v = r.date_b;
      }
  }
  w.user_wake_date = v;
}

}  // namespace pes::ml
