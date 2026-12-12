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

bool same_subject(const Contract& a, const Contract& b) { return a.kind == b.kind && a.subject == b.subject; }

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

Contract* find_loan_contract(ContractStation& s, uint32_t player, uint32_t buyer, uint32_t seller) {
  for (Contract& c : s.contracts)
    if (c.kind == kContractTeam && !is_invalid_date(c.loan_date) && c.player == player && c.buyer == buyer && c.subject == seller) return &c;
  return nullptr;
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

void on_slot_closed(ContractStation& s, const Negotiation& n, uint32_t date, uint32_t today, DealsReport* r) {
  std::vector<uint16_t> ids;  // every round's live contract, not only the last (unique, round order)
  for (const Round& rd : n.rounds)
    if (live(s, rd) && std::find(ids.begin(), ids.end(), rd.contract) == ids.end()) ids.push_back(rd.contract);
  if (r && !ids.empty()) r->station_messages.push_back({kMsgSlotClosed, ids.front()});
  if (date == today || is_invalid_date(date)) {
    for (uint16_t id : ids) unregister_contract(s, id, r);
  } else if (!ids.empty()) {
    s.deferred.push_back({date, std::move(ids)});
  }
}

std::optional<uint32_t> slot_subject(const ContractStation& s, const TrackerSlot& slot) {
  for (const Negotiation& n : slot.negotiations)
    if (const Contract* c = negotiation_identity(s, n)) return contract_player(*c);
  return std::nullopt;
}

void clear_offer_entry(UserDeals& d, uint32_t player) {
  for (OfferEntry& e : d.offers)
    if (!e.empty() && uint16_t(e.ref) == uint16_t(player)) { e = OfferEntry{}; return; }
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
    on_slot_closed(d.station, n, date, today, r);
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
        if (r) r->handle_set_removals.insert(r->handle_set_removals.end(), expired.begin(), expired.end());
      } else if (D && !A) {
        if (close_slot(d, list, i, false, today, r)) {
          reported_118 = true;
          if (r) r->manager_messages.push_back({kManagerMsgSlotClosed, int(list)});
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

void station_daily_step(ContractStation& s, uint32_t today, DealsReport* r) {
  for (size_t i = 0; i < s.deferred.size();) {
    if (date_before(today, s.deferred[i].date)) { ++i; continue; }
    const std::vector<uint16_t> ids = std::move(s.deferred[i].ids);
    s.deferred.erase(s.deferred.begin() + std::ptrdiff_t(i));
    for (uint16_t id : ids) unregister_contract(s, id, r);
  }
  std::vector<uint16_t> ended;
  for (Contract& c : s.contracts) {
    if (c.status == 4 && has_date(c.status_date) && !date_before(today, c.status_date)) {  // date == today activates
      c.status = 5;
      if (r) r->apply_requests.push_back(c.id);
    } else if (c.status == 7) {
      ended.push_back(c.id);
    }
  }
  for (uint16_t id : ended) unregister_contract(s, id, r);
}

AddResult add_negotiation(UserDeals& d, size_t list, Negotiation n, DealsReport* r) {
  if (list > 2) return AddResult::Unsupported;
  const Contract* id = identity(d.station, n);
  if (!id) return AddResult::NoSubject;
  const Contract subject = *id;
  // The same subject anywhere: the given list first, then the others.
  const size_t order[3] = {list, list == 0 ? size_t(1) : 0, 2};
  for (size_t l : order)
    for (TrackerSlot& s : d.lists[l])
      for (Negotiation& e : s.negotiations)
        if (const Contract* c = identity(d.station, e); c && same_subject(*c, subject)) { e = std::move(n); return AddResult::Replaced; }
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
