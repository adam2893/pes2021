// See user_tracker.h. Provenance: FINDINGS session 99 and private-reference/t7/a7/notes.md (static reads, probable).
#include "ml/user_tracker.h"

#include <algorithm>
#include <optional>

namespace pes::ml {

namespace {

uint32_t next_day(uint32_t d) { return date_from_day_number(day_number(d) + 1); }

// The contract of a round when it is still registered.
const Contract* live(const ContractStation& s, const Round& r) { return find_contract(s, r.contract); }

const Contract* identity(const ContractStation& s, const Negotiation& n) { return negotiation_identity(s, n); }

const Contract* last_live(const ContractStation& s, const Negotiation& n) {
  return n.rounds.empty() ? nullptr : live(s, n.rounds.back());
}

// Negotiation_SameSubject (0x140F77B80, decompile session 123): the first live round handle of each negotiation, compared as handles
// (sub_140EDF5E0): the same registered contract. Station ids are unique among live contracts, so the identity contracts' ids compare.
// (Before session 123 the port compared kind and payload subject, which made every incoming TeamContract (subject = the user club as
// seller) replace the previous one.)
bool same_subject(const Contract& a, const Contract& b) { return a.id == b.id; }

}  // namespace

const Contract* negotiation_identity(const ContractStation& s, const Negotiation& n) {
  for (const Round& r : n.rounds)
    if (const Contract* c = find_contract(s, r.contract)) return c;
  return nullptr;
}

const Contract* find_contract(const ContractStation& s, uint16_t id) {
  if (id == kNoContract) return nullptr;
  for (const Contract& c : s.contracts)
    if (c.id == id) return &c;
  return nullptr;
}

const Contract* find_loan_contract(const ContractStation& s, uint32_t player, uint32_t buyer, uint32_t seller, uint8_t status) {
  for (const Contract& c : s.contracts)
    if (c.kind == kContractTeam && !is_invalid_date(c.loan_date) && (status == 0 || c.status == status) && c.player == player &&
        c.buyer == buyer && c.subject == seller)
      return &c;
  return nullptr;
}
Contract* find_loan_contract(ContractStation& s, uint32_t player, uint32_t buyer, uint32_t seller, uint8_t status) {
  return const_cast<Contract*>(find_loan_contract(std::as_const(s), player, buyer, seller, status));
}

uint16_t register_contract(ContractStation& s, Contract c, uint8_t status) {
  if (c.id == kNoContract) {
    if (!s.free_ids.empty()) { c.id = s.free_ids.front(); s.free_ids.erase(s.free_ids.begin()); }
    else if (s.max_id == kNoContract) c.id = 0;
    else if (s.max_id < kNoContract - 1) c.id = uint16_t(s.max_id + 1);
    else return kNoContract;
    if (s.max_id == kNoContract || c.id > s.max_id) s.max_id = c.id;  // the game raises max after every allocation (0x140F5814A)
  } else {
    for (Contract& e : s.contracts)
      if (e.id == c.id) { e.status = status; return e.id; }
    s.free_ids.erase(std::remove(s.free_ids.begin(), s.free_ids.end(), c.id), s.free_ids.end());
    if (s.max_id == kNoContract || c.id > s.max_id) s.max_id = c.id;
  }
  c.status = status;
  c.serial = ++s.next_serial;
  s.contracts.push_back(std::move(c));
  return s.contracts.back().id;
}

bool unregister_contract(ContractStation& s, uint16_t id, DealsReport* r) {
  const auto it = std::find_if(s.contracts.begin(), s.contracts.end(), [&](const Contract& c) { return c.id == id; });
  if (it == s.contracts.end()) return false;
  s.contracts.erase(it);
  s.free_ids.push_back(id);
  if (r) r->station_messages.push_back({kMsgUnregistered, id});
  return true;
}

void on_slot_closed(UserDeals& d, const Negotiation& n, uint32_t date, uint32_t today, DealsReport* r) {
  ContractStation& s = d.station;
  std::vector<uint16_t> ids;  // every round's live contract, not only the last (unique, round order)
  for (const Round& rd : n.rounds)
    if (live(s, rd) && std::find(ids.begin(), ids.end(), rd.contract) == ids.end()) ids.push_back(rd.contract);
  if (r && !ids.empty()) r->station_messages.push_back({kMsgSlotClosed, ids.front()});
  if (date == today || is_invalid_date(date)) {
    for (uint16_t id : ids) release_contract(d, id, r);  // an id a nested release already took is skipped (false)
  } else if (!ids.empty()) {
    s.deferred.push_back({date, std::move(ids)});
  }
}

namespace {

// Negotiation_CollectContractIds (0x140F779B0): does a live round hold the contract?
bool holds_live(const ContractStation& s, const Negotiation& n, uint16_t id) {
  return std::any_of(n.rounds.begin(), n.rounds.end(), [&](const Round& rd) { return rd.contract == id && live(s, rd); });
}

}  // namespace

void agent_purge(UserDeals& d, uint16_t id) {
  if (id == kNoContract) return;
  for (auto& list : d.agent_lists)
    list.erase(std::remove_if(list.begin(), list.end(), [&](const Negotiation& n) { return holds_live(d.station, n, id); }), list.end());
  d.agent_posted.erase(std::remove_if(d.agent_posted.begin(), d.agent_posted.end(),
                                      [&](const UserDeals::Posted& p) { return holds_live(d.station, p.negotiation, id); }),
                       d.agent_posted.end());
}

bool round_uses_window_end(uint32_t user_club, uint8_t round_kind, const Contract& c) {
  if (user_club == 0xFFFFFFFFu) return false;
  if (round_kind == 1) return c.kind == kContractTeam && uint32_t(c.subject) == user_club;
  if (round_kind == 2) return c.buyer == user_club;
  return false;
}

bool team_contract_includes(const Contract& tc, uint64_t player) {
  return std::find(tc.members.begin(), tc.members.end(), player) != tc.members.end();
}

const Negotiation* exchange_negotiation(const UserDeals& d, uint64_t player, uint32_t club) {
  for (const UserDeals::Posted& p : d.agent_posted)
    if (const Contract* c = p.negotiation.rounds.empty() ? nullptr : live(d.station, p.negotiation.rounds.back());
        c && c->kind == kContractPlayer && c->subject == player && c->buyer == club)
      return &p.negotiation;
  return nullptr;
}

std::optional<std::vector<uint16_t>> agent_group_last_contracts(const UserDeals& d, uint16_t id) {
  std::optional<ContractRef> group;
  for (const UserDeals::Posted& p : d.agent_posted)
    if (holds_live(d.station, p.negotiation, id)) { group = p.group; break; }
  if (!group) return std::nullopt;
  std::vector<uint16_t> out;
  for (const UserDeals::Posted& p : d.agent_posted)
    if (p.group == *group && !p.negotiation.rounds.empty() && live(d.station, p.negotiation.rounds.back()))
      out.push_back(p.negotiation.rounds.back().contract);
  return out;
}

namespace {

// ComAgent_OnContractUnregistered (0x140F93210), the 0x10C0014 listener; `c` is still registered (see release_contract).
void agent_on_unregistered(UserDeals& d, const Contract& c, DealsReport* r) {
  // The contract's group (ContractGroups_List lookup by the contract): the group of a list-4 negotiation holding it, read before the purge.
  std::optional<ContractRef> group;
  for (const UserDeals::Posted& p : d.agent_posted)
    if (holds_live(d.station, p.negotiation, c.id)) { group = p.group; break; }
  // The user's own TeamContract is not on list 4; its group is named by the contract its exchange players' contracts were posted for.
  for (const UserDeals::Posted& p : d.agent_posted)
    if (!group && p.group == ContractRef{c.id, c.serial}) group = p.group;
  agent_purge(d, c.id);
  if (c.status == 6) return;
  if (!group) return;  // no list-4 negotiation shares a group with it: nothing to collect
  // EvaluateNegotiation(list 4, flag 1): the same-group negotiations in list order (a copy: the steps below change list 4).
  std::vector<UserDeals::Posted> collected;
  for (const UserDeals::Posted& p : d.agent_posted)
    if (p.group == *group) collected.push_back(p);
  if (c.kind == kContractPlayer) {  // LABEL_32: the released PlayerContract's player is an exchange player of a group TeamContract
    for (const UserDeals::Posted& p : collected)
      for (const Round& rd : p.negotiation.rounds)
        if (const Contract* tc = live(d.station, rd); tc && tc->kind == kContractTeam && team_contract_includes(*tc, c.subject)) return;
  }
  for (const UserDeals::Posted& p : collected) {
    if (p.negotiation.rounds.empty()) continue;
    const Contract* last = live(d.station, p.negotiation.rounds.back());
    if (!last) continue;
    if (round_uses_window_end(p.user_club, 1, *last) ||last->status == 4 || last->status == 5) agent_purge(d, last->id);
    else on_slot_closed(d, p.negotiation, kDateInvalid, kDateInvalid, r);  // ComAgent_PostSlotClosedToday (0x10C000E, today)
  }
}

}  // namespace

bool release_contract(UserDeals& d, uint16_t id, DealsReport* r) {
  const Contract* c = find_contract(d.station, id);
  if (!c) return false;
  const Contract copy = *c;
  agent_on_unregistered(d, copy, r);
  if (!unregister_contract(d.station, id, r)) return false;
  // The game's rounds hold weak handles, dead from here on; the port's hold the number, which the next contract gets. (The agent's lists dropped theirs above.)
  for (auto& list : d.lists)
    for (TrackerSlot& slot : list)
      for (Negotiation& n : slot.negotiations)
        for (Round& rd : n.rounds)
          if (rd.contract == id) rd.contract = kNoContract;
  return true;
}

std::vector<uint16_t> superseded_contracts(const UserDeals& d, const std::vector<Negotiation>& negotiations) {
  std::vector<uint16_t> seen;  // the kept contracts first, then the superseded ones
  for (const Negotiation& n : negotiations)
    if (const Contract* c = last_live(d.station, n); c && c->status == 4) seen.push_back(c->id);
  const std::ptrdiff_t kept = std::ptrdiff_t(seen.size());
  for (const Negotiation& n : negotiations)
    for (const Round& rd : n.rounds)
      if (live(d.station, rd) && std::find(seen.begin(), seen.end(), rd.contract) == seen.end()) seen.push_back(rd.contract);
  return {seen.begin() + kept, seen.end()};
}

void agent_post(UserDeals& d, Negotiation n, ContractRef group, uint32_t user_club) {
  d.agent_posted.push_back({std::move(n), group, user_club});
}

void agent_store(UserDeals& d, const Negotiation& n) {
  const Contract* c = identity(d.station, n);
  if (!c) return;
  for (UserDeals::Posted& p : d.agent_posted)
    if (const Contract* held = identity(d.station, p.negotiation); held && same_subject(*held, *c)) { p.negotiation = n; return; }
}

std::optional<uint32_t> slot_subject(const ContractStation& s, const TrackerSlot& slot) {
  for (const Negotiation& n : slot.negotiations)
    if (const Contract* c = negotiation_identity(s, n)) return contract_player(*c);
  return std::nullopt;
}

std::vector<uint32_t> negotiated_players(const UserDeals& d) {
  std::vector<uint32_t> out;
  for (const auto& list : d.lists)
    for (const TrackerSlot& slot : list)
      for (const Negotiation& n : slot.negotiations) {
        const Contract* c = n.rounds.empty() ? nullptr : live(d.station, n.rounds.back());
        if (!c || !(c->status == 1 || c->status == 3 || c->status == 4)) continue;
        out.push_back(contract_player(*c));
        if (c->kind == kContractTeam) for (uint64_t m : c->members) out.push_back(uint32_t(m));
      }
  return out;
}

const Contract* slot_round_contract(const ContractStation& s, const TrackerSlot& slot, uint8_t kind, size_t back) {
  for (const Negotiation& n : slot.negotiations) {
    if (back >= n.rounds.size()) continue;
    if (const Contract* c = live(s, n.rounds[n.rounds.size() - 1 - back]); c && (kind == kContractAnyKind || c->kind == kind)) return c;
  }
  return nullptr;
}

void clear_offer_entry(UserDeals& d, uint32_t player) {
  for (OfferEntry& e : d.offers)
    if (!e.empty() && uint16_t(e.ref) == uint16_t(player)) { e = OfferEntry{}; return; }
}

const std::vector<uint16_t>* queued_deal_of(const UserDeals& d, uint32_t player) {
  for (const std::vector<uint16_t>& deal : d.queued)
    if (std::any_of(deal.begin(), deal.end(), [&](uint16_t id) {
          const Contract* c = find_contract(d.station, id);
          return c && contract_player(*c) == player;
        }))
      return &deal;
  return nullptr;
}

std::vector<uint32_t> queued_deal_players(const UserDeals& d) {
  std::vector<uint32_t> out;
  for (const std::vector<uint16_t>& deal : d.queued) {
    const Contract* tc = nullptr;
    const Contract* pc = nullptr;
    for (uint16_t id : deal) {
      const Contract* c = find_contract(d.station, id);
      if (!c) continue;
      if (c->kind == kContractTeam) { tc = c; break; }
      if (c->kind == kContractPlayer) pc = c;  // the last one stands (the loop keeps overwriting it)
    }
    if (tc) {
      out.push_back(tc->player);
      for (uint64_t m : tc->members) out.push_back(uint32_t(m));
    } else if (pc) {
      out.push_back(uint32_t(pc->subject));
    }
  }
  return out;
}

std::vector<uint32_t> offer_table_players(const UserDeals& d) {
  std::vector<uint32_t> out;
  for (const OfferEntry& e : d.offers)
    if (!e.empty()) out.push_back(uint32_t(uint16_t(e.ref)));
  return out;
}

void withdraw_last_round(UserDeals& d, const Negotiation& n, DealsReport* r) {
  const Contract* id = identity(d.station, n);
  if (!id) return;
  const uint16_t subject = id->id;
  const auto same = [&](const Negotiation& e) { const Contract* c = identity(d.station, e); return c && c->id == subject; };
  const auto take_back = [](std::vector<Round>& rounds) { rounds.pop_back(); return rounds.empty(); };  // true: nothing is left
  for (auto& list : d.lists) {
    for (TrackerSlot& slot : list) {
      const auto e = std::find_if(slot.negotiations.begin(), slot.negotiations.end(), same);
      if (e != slot.negotiations.end() && take_back(e->rounds)) slot.negotiations.erase(e);
    }
    std::erase_if(list, [](const TrackerSlot& s) { return s.negotiations.empty(); });
  }
  for (auto& list : d.agent_lists) std::erase_if(list, same);
  std::erase_if(d.agent_posted, [&](UserDeals::Posted& p) {
    return same(p.negotiation) && p.negotiation.rounds.size() >= n.rounds.size() && take_back(p.negotiation.rounds);
  });
  const uint16_t last = n.rounds.back().contract;
  if (n.rounds.size() > 1 && n.rounds[n.rounds.size() - 2].contract == last) return;
  for (Contract& c : d.station.contracts)
    if (c.id == last) { c.status = 6; release_contract(d, last, r); return; }
}

bool close_slot(UserDeals& d, size_t list, size_t index, bool today_flag, uint32_t today, DealsReport* r) {
  if (list >= d.lists.size() || index >= d.lists[list].size()) return false;
  if (list == 0)
    if (const std::optional<uint32_t> p = slot_subject(d.station, d.lists[0][index])) clear_offer_entry(d, *p);
  const uint32_t date = today_flag ? today : next_day(today);
  // The negotiations are copied out first: unregistering contracts must not disturb the walk.
  const std::vector<Negotiation> ns = d.lists[list][index].negotiations;
  for (const Negotiation& n : ns) {
    const Round* last = n.rounds.empty() ? nullptr : &n.rounds.back();
    if (!last || !live(d.station, *last)) continue;
    for (Contract& c : d.station.contracts)
      if (c.id == last->contract) c.status = 2;  // the status date is left as it is (not read)
    on_slot_closed(d, n, date, today, r);
  }
  d.lists[list][index].negotiations.clear();
  return true;
}

void tracker_daily_step(UserDeals& d, uint32_t today, bool event31, DealsReport* r) {
  bool reported_118 = false;
  for (size_t list = 0; list < d.lists.size(); ++list) {
    std::vector<TrackerSlot>& slots = d.lists[list];
    for (size_t i = 0; i < slots.size(); ++i) {  // indices stay stable: compaction waits for the end of the list
      bool R = false, E = false, A = false, D = false;
      std::vector<uint64_t> expired;  // subjects of the negotiations that raised E
      for (const Negotiation& n : slots[i].negotiations) {
        if (const Contract* c = last_live(d.station, n)) {
          if (c->status == 5) R = true;
          else if (c->status == 2 && date_before(n.rounds.back().date_a, today)) {  // strict: date A == today does not close
            E = true;
            if (const Contract* id = identity(d.station, n); id && id->kind == kContractPlayer) expired.push_back(id->subject);
          } else if (c->status == 4) A = true;
        }
        // Date B of the last round only (Negotiation_LastRound 0x140ADF6F0), tested whether or not its contract is live; strict.
        // shortcut: a negotiation without rounds is skipped (the game compares Date_Invalid), revisit if a producer can create one.
        if (!n.rounds.empty() && date_before(n.rounds.back().date_b, today)) D = true;
      }
      if (R) {
        slots[i].negotiations.clear();  // no status change, no message
      } else if (E) {
        close_slot(d, list, i, false, today, r);
        for (const uint64_t player : expired) std::erase(d.unseen, uint32_t(player));
        if (r) r->handle_set_removals.insert(r->handle_set_removals.end(), expired.begin(), expired.end());
      } else if (D && !A) {
        const Contract* subject = identity(d.station, slots[i].negotiations.front());
        const uint32_t player = subject ? contract_player(*subject) : 0xFFFFFFFFu;
        if (close_slot(d, list, i, false, today, r)) {
          reported_118 = true;
          if (r) {
            r->manager_messages.push_back({kManagerMsgSlotClosed, int(list)});
            r->closed_players.push_back(player);
          }
        }
      }
    }
    slots.erase(std::remove_if(slots.begin(), slots.end(), [](const TrackerSlot& s) { return s.negotiations.empty(); }), slots.end());
  }
  if (reported_118 && event31 && r) r->manager_messages.push_back({kManagerMsgSlotsClosedEvent, 0});
  if (event31) d.offers = {};
  // U1: user offers in list 0 still waiting for the CPU club's answer (U2, not ported).
  if (r)
    for (const TrackerSlot& slot : d.lists[0])
      for (const Negotiation& n : slot.negotiations)
        if (const Contract* c = last_live(d.station, n); c && c->status == 1 && n.rounds.back().kind == 1 && !date_before(today, n.rounds.back().date_a) &&
                                                         std::find(r->unanswered_offers.begin(), r->unanswered_offers.end(), c->id) == r->unanswered_offers.end())
          r->unanswered_offers.push_back(c->id);
}

ContractRef reference(const Contract& c) { return {c.id, c.serial}; }

const Contract* live(const ContractStation& s, ContractRef ref) {
  if (ref.id == kNoContract || ref.serial == 0) return nullptr;
  const Contract* c = find_contract(s, ref.id);
  return c && c->serial == ref.serial ? c : nullptr;
}
Contract* live(ContractStation& s, ContractRef ref) { return const_cast<Contract*>(live(std::as_const(s), ref)); }

namespace {

bool holds(const ContractStation& s, const std::vector<ContractRef>& v, const Contract& c) {
  return std::any_of(v.begin(), v.end(), [&](ContractRef r) { return live(s, r) == &c; });
}

// The first live reference in `v` matching `pred`; v.end() when none.
template <class Pred> std::vector<ContractRef>::iterator find_live(const ContractStation& s, std::vector<ContractRef>& v, Pred pred) {
  return std::find_if(v.begin(), v.end(), [&](ContractRef r) { const Contract* c = live(s, r); return c && pred(*c); });
}

// The station apply step by contract kind (true: unregister). See station_daily_step.
bool apply_unregisters(UserDeals& d, const Contract& c, uint32_t today, WindowEndFn window_end, const void* ctx) {
  if (date_before(today, c.status_date)) return false;
  if (c.kind == kContractPlayer) {  // 0x140F56C20
    const Contract* e = find_entry(d, uint32_t(c.subject));
    return !(e && !date_before(e->end, today));
  }
  if (c.kind == kContractTeam) {  // 0x140F56F30
    if (c.resell) {  // option kind 5 held: only an enabled option (status byte +2 set) survives the prune
      const uint32_t later = (c.status_date & 0xFFFF0000u) | uint16_t(c.status_date + 3);
      const std::optional<uint32_t> end = window_end ? window_end(ctx, later) : std::nullopt;
      if (!end) {
        if (!d.first_unsupported.set()) d.first_unsupported = {today, c.id};
        return false;
      }
      if (!date_before(*end, today)) return false;
    }
    if (is_invalid_date(c.loan_date)) return true;
    if ((holds(d.station, d.loaned_in, c) || holds(d.station, d.loaned_out, c)) && !date_before(c.loan_date, today)) return false;
    return true;
  }
  return false;  // other kinds (0x140F21490): kept
}

}  // namespace

void station_daily_step(UserDeals& d, uint32_t today, WindowEndFn window_end, const void* ctx, DealsReport* r) {
  ContractStation& s = d.station;
  std::vector<uint16_t> ended;
  for (size_t i = 0; i < s.contracts.size(); ++i) {
    Contract& c = s.contracts[i];
    bool apply = false;
    if (c.status == 4) {
      if (has_date(c.status_date) && !date_before(today, c.status_date)) {  // date == today activates
        c.status = 5;
        if (r) r->apply_requests.push_back(c.id);
        apply = true;
      }
    } else if (c.status == 5) {
      apply = true;
    } else if (c.status == 7) {
      ended.push_back(c.id);
    }
    // Entries unknown (a World loaded from a dump): the apply step cannot be decided; the contract stays registered (as before session 122).
    if (apply && d.entries_known && apply_unregisters(d, s.contracts[i], today, window_end, ctx)) ended.push_back(s.contracts[i].id);
  }
  for (uint16_t id : ended) release_contract(d, id, r);
  // ContractStation_ProcessDeferred (0x140F57460), after the activation in ContractStation_DailyPass (0x140F59140): the deferred map is
  // keyed by contract id, so the entries due today or earlier are released in ascending id order (an id already released is skipped).
  std::vector<uint16_t> due;
  for (size_t i = 0; i < s.deferred.size();) {
    if (date_before(today, s.deferred[i].date)) { ++i; continue; }
    due.insert(due.end(), s.deferred[i].ids.begin(), s.deferred[i].ids.end());
    s.deferred.erase(s.deferred.begin() + std::ptrdiff_t(i));
  }
  std::sort(due.begin(), due.end());
  due.erase(std::unique(due.begin(), due.end()), due.end());
  for (uint16_t id : due) release_contract(d, id, r);
}

const Contract* find_entry(const UserDeals& d, uint32_t player) {
  for (ContractRef ref : d.entries)
    if (const Contract* c = live(d.station, ref); c && c->kind == kContractPlayer && uint32_t(c->subject) == player) return c;
  return nullptr;
}

void on_deal_executed(UserDeals& d, uint16_t pc) {
  const Contract* deal = find_contract(d.station, pc);
  if (!deal || deal->kind != kContractPlayer) return;
  const uint32_t player = uint32_t(deal->subject);
  const ContractRef ref = reference(*deal);
  // The scan erases dead entries in place (the order of the live ones is kept); the first live one about the player is replaced.
  d.entries.erase(std::remove_if(d.entries.begin(), d.entries.end(), [&](ContractRef e) { return !live(d.station, e); }), d.entries.end());
  const auto it = find_live(d.station, d.entries, [&](const Contract& c) { return c.kind == kContractPlayer && uint32_t(c.subject) == player; });
  if (it == d.entries.end()) { d.entries.push_back(ref); return; }
  live(d.station, *it)->status = 7;
  *it = ref;
}

bool on_user_move(UserDeals& d, uint32_t user_club, const UserMoveRecord& m, DealsReport* r) {
  bool fee_reached = false;
  ContractStation& s = d.station;
  const Contract* pc = m.pc == kNoContract ? nullptr : find_contract(s, m.pc);
  auto about = [](uint32_t player) { return [player](const Contract& c) { return contract_player(c) == player; }; };
  auto erase_live = [&](std::vector<ContractRef>& v, std::vector<ContractRef>::iterator it) { v.erase(it); };
  // sub_140EF1050 / sub_140EF11E0 (type 2): the TeamContract whose seller is the move's `to` and whose player is the move's
  auto returned = [&](const Contract& c) { return c.kind == kContractTeam && uint32_t(c.subject) == m.to && c.player == m.player; };
  if (m.from == user_club) {
    if (pc) {  // the entry about the move PlayerContract's player: status 7, erased
      if (auto it = find_live(s, d.entries, about(uint32_t(pc->subject))); it != d.entries.end()) {
        fee_reached = live(s, *it)->offer_value <= m.fee;
        live(s, *it)->status = 7;
        erase_live(d.entries, it);
      }
    }
    if (m.type == 1) {  // a loan out: the station's loan TeamContract (buyer = to, seller = from)
      const Contract* tc = find_loan_contract(s, m.player, m.to, m.from, 4);  // status filter 4, then 5 (asm 0x140EFC632 / 0x140EFC69A)
      if (!tc) tc = find_loan_contract(s, m.player, m.to, m.from, 5);
      if (tc) d.loaned_out.push_back(reference(*tc));
    } else if (m.type == 2) {  // a loan return to the parent club: the loaned-in TeamContract about the player
      if (auto it = find_live(s, d.loaned_in, returned); it != d.loaned_in.end()) erase_live(d.loaned_in, it);
    } else if (m.type == 0 || (m.type >= 4 && m.type <= 6)) {  // the entry about the player erased and its contract unregistered
      if (auto it = find_live(s, d.entries, about(m.player)); it != d.entries.end()) {
        const uint16_t id = live(s, *it)->id;
        erase_live(d.entries, it);
        release_contract(d, id, r);
      }
    }
    return fee_reached;
  }
  if (m.to != user_club) return false;
  if (pc && pc->kind == kContractPlayer) {
    const ContractRef ref = reference(*pc);
    const auto it = find_live(s, d.entries, about(uint32_t(pc->subject)));
    if (it == d.entries.end()) d.entries.push_back(ref);
    else if (!(*it == ref)) { live(s, *it)->status = 7; *it = ref; }
  }
  if (m.type == 1) {  // a loan in
    const Contract* tc = find_loan_contract(s, m.player, m.to, m.from, 4);  // asm 0x140EFCFDB / 0x140EFD04A
    if (!tc) tc = find_loan_contract(s, m.player, m.to, m.from, 5);
    if (tc) d.loaned_in.push_back(reference(*tc));
  } else if (m.type == 2) {  // a loaned-out player back: his loaned-out TeamContract erased
    if (auto it = find_live(s, d.loaned_out, returned); it != d.loaned_out.end()) erase_live(d.loaned_out, it);
  }
  return false;
}

void on_buyout_move(UserDeals& d, uint32_t user_club, const UserMoveRecord& m) {
  ContractStation& s = d.station;
  if (!(m.from == user_club)) {
    if (!(m.to == user_club)) return;
    // to the user club: every loaned-in TeamContract with seller = from and this player -> status 7, erased; then the move's PC appended
    for (auto it = d.loaned_in.begin(); it != d.loaned_in.end();) {
      Contract* c = live(s, *it);
      if (!c) { it = d.loaned_in.erase(it); continue; }
      if (uint32_t(c->subject) == m.from && c->player == m.player) { c->status = 7; it = d.loaned_in.erase(it); }
      else ++it;
    }
    if (const Contract* pc = m.pc == kNoContract ? nullptr : find_contract(s, m.pc)) d.entries.push_back(reference(*pc));
    return;
  }
  // from the user club: the entry about the player -> status 7, erased; loaned-out TeamContracts with buyer = to and this player likewise
  for (auto it = d.entries.begin(); it != d.entries.end();) {
    Contract* c = live(s, *it);
    if (!c) { it = d.entries.erase(it); continue; }
    if (c->kind == kContractPlayer && uint32_t(c->subject) == m.player) { c->status = 7; d.entries.erase(it); break; }
    ++it;
  }
  for (auto it = d.loaned_out.begin(); it != d.loaned_out.end();) {
    Contract* c = live(s, *it);
    if (!c) { it = d.loaned_out.erase(it); continue; }
    if (c->buyer == m.to && c->player == m.player) { c->status = 7; it = d.loaned_out.erase(it); }
    else ++it;
  }
}

AddResult add_negotiation(UserDeals& d, size_t list, Negotiation n, DealsReport* r) {
  if (list > 2) return AddResult::Unsupported;
  const Contract* id = identity(d.station, n);
  if (!id) return AddResult::NoSubject;
  const Contract subject = *id;
  // The same subject anywhere: the given list first, then the others.
  const size_t order[3] = {list, list == 0 ? size_t(1) : 0, 2};
  for (size_t l : order)
    for (size_t i = 0; i < d.lists[l].size(); ++i)
      for (Negotiation& e : d.lists[l][i].negotiations)
        if (const Contract* c = identity(d.station, e); c && same_subject(*c, subject)) {
          e = std::move(n);
          d.changed.emplace_back(l, i);
          if (const uint32_t player = contract_player(subject); player != 0xFFFFFFFFu) d.note_unseen(player);
          return AddResult::Replaced;
        }
  if (list == 1) {  // 0x140F093E0's list-1 branch: a TeamContract only (Negotiation_LastRound's contract), message 46
    const Contract* last = find_contract(d.station, n.rounds.back().contract);
    if (!last || last->kind != kContractTeam) return AddResult::NoSlot;
    if (r) r->manager_messages.push_back({kManagerMsgIncomingOffer, int(last->id)});
    d.lists[1].push_back({{std::move(n)}});
    return AddResult::Appended;
  }
  if (list == 2) return AddResult::NoSlot;  // no insertion branch for list 2
  if (subject.kind != kContractPlayer) return AddResult::NoSubject;
  for (TrackerSlot& s : d.lists[0])
    for (const Negotiation& e : s.negotiations)
      if (const Contract* c = identity(d.station, e);
          c && c->kind == kContractTeam && std::find(c->members.begin(), c->members.end(), subject.subject) != c->members.end()) {
        s.negotiations.push_back(std::move(n));
        return AddResult::Joined;
      }
  return AddResult::NoSlot;
}

}  // namespace pes::ml
