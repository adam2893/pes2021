// A7 stage 1 (ml/user_tracker.h), no game data. Acceptance criteria are docs/a7-stage1-tracker-2026-12-09.md section 3 (C1, C2, C4):
//  C1 unit tests per rule with the boundaries: date A == today does not close (E strict); date B == today does not close (D strict);
//     activation on date == today activates; R beats E beats D; A blocks D but not E; compaction only after the whole list; unregister
//     covers every round's contract; a deferred unregister fires on its date and not before; free-list id reuse; unknown id no-op.
//  C2 continuation: a non-empty tracker built through add_negotiation, saved (session and career), loaded, run N days: same hash as the
//     uninterrupted run; the hash covers the station, the deferred list and the tracker; an older save version is refused.
// The rules are static reads (probable); these tests pin the port's reading of them, they do not verify the game.
#include <algorithm>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/ml_day.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kToday = make_date(2021, 8, 10);
static const uint32_t kYesterday = make_date(2021, 8, 9);
static const uint32_t kTomorrow = make_date(2021, 8, 11);

static uint16_t reg(UserDeals& d, uint64_t subject, uint8_t status, uint8_t kind = kContractPlayer, uint32_t sdate = kDateInvalid,
                    std::vector<uint64_t> members = {}) {
  Contract c;
  c.kind = kind; c.subject = subject; c.status_date = sdate; c.members = std::move(members);
  return register_contract(d.station, std::move(c), status);
}
static Negotiation neg(std::vector<uint16_t> ids, uint32_t date_a = kDateInvalid, uint32_t date_b = kDateInvalid) {
  Negotiation n;
  for (uint16_t id : ids) n.rounds.push_back({id, 1, date_a, date_b});
  return n;
}
static uint8_t status_of(const UserDeals& d, uint16_t id) { const Contract* c = find_contract(d.station, id); return c ? c->status : 0xFF; }
static bool has_msg(const DealsReport& r, uint32_t id, int arg) {
  for (auto& [m, a] : r.manager_messages) if (m == id && a == arg) return true;
  return false;
}
static size_t slots(const UserDeals& d, size_t list) { return d.lists[list].size(); }
static size_t nego(const UserDeals& d, size_t list, size_t slot) { return d.lists[list][slot].negotiations.size(); }

// One list-1 slot with one single-round negotiation: contract status `status`, dates A and B.
static uint16_t one(UserDeals& d, uint64_t subject, uint8_t status, uint32_t a, uint32_t b) {
  Contract c;  // list 1 keeps TeamContracts only (0x140F093E0, session 119); the slot's player is the TeamContract's player
  c.kind = kContractTeam; c.subject = subject; c.player = uint32_t(subject);
  const uint16_t id = register_contract(d.station, std::move(c), status);
  CHECK(add_negotiation(d, 1, neg({id}, a, b)) == AddResult::Appended);
  return id;
}

// A list-1 slot holding a PlayerContract, built directly as stage 1 modelled it: the E rule's handle-set removal is read for PlayerContract
// subjects only (the handle a TeamContract slot would give is unread), and add_negotiation no longer inserts PlayerContracts into list 1.
static uint16_t pc_slot(UserDeals& d, uint64_t subject, uint8_t status, uint32_t a, uint32_t b) {
  const uint16_t id = reg(d, subject, status);
  d.lists[1].push_back({{neg({id}, a, b)}});
  return id;
}

int main() {
  // Ids: 0 first, then max + 1, the free list first (its first entry: two freed ids come back in list order), unknown id no-op,
  // unregister reports 0x10C0014.
  {
    UserDeals d;
    CHECK(d.station.max_id == kNoContract && d.empty());
    const uint16_t a = reg(d, 10, 1), b = reg(d, 11, 1);
    CHECK(a == 0 && b == 1 && d.station.max_id == 1 && status_of(d, a) == 1);
    DealsReport r;
    CHECK(unregister_contract(d.station, a, &r) && !find_contract(d.station, a));
    CHECK(r.station_messages.size() == 1 && r.station_messages[0].first == kMsgUnregistered && r.station_messages[0].second == a);
    const auto before = d.station.contracts.size();
    DealsReport r2;
    CHECK(!unregister_contract(d.station, 77, &r2) && !unregister_contract(d.station, a, &r2) && r2.station_messages.empty());
    CHECK(d.station.contracts.size() == before);
    CHECK(reg(d, 12, 1) == a);  // the freed id comes back before max + 1
    CHECK(reg(d, 13, 1) == 2);
    {  // first-out: free 2 then b, they come back as 2 then b
      UserDeals e = d;
      CHECK(unregister_contract(e.station, 2) && unregister_contract(e.station, b));
      CHECK(reg(e, 20, 1) == 2 && reg(e, 21, 1) == b && reg(e, 22, 1) == 3);
    }
    Contract inforce; inforce.id = 9; inforce.subject = 99;  // an existing contract registered with status 5 under its own id
    CHECK(register_contract(d.station, inforce, 5) == 9 && status_of(d, 9) == 5 && d.station.max_id == 9);
    CHECK(register_contract(d.station, inforce, 6) == 9 && status_of(d, 9) == 6 && d.station.contracts.size() == 4);
  }
  // Session 103 (approval of the station-id correction): id 0 is a valid identity end to end, the registry's top end, and the free list
  // across a save. Registry ends: the last id handed out is 0xFFFE (0xFFFF is kNoContract); a full registry refuses without a change and
  // still serves the free list (assembly 0x140F58050: 0xFFFF aborts; probable).
  {
    UserDeals d;
    d.station.max_id = 0xFFFD;
    CHECK(reg(d, 1, 1) == 0xFFFE && d.station.max_id == 0xFFFE);
    const UserDeals full = d;
    CHECK(reg(d, 2, 1) == kNoContract && d.station.contracts.size() == full.station.contracts.size() && d.station.max_id == 0xFFFE);
    CHECK(unregister_contract(d.station, 0xFFFE) && reg(d, 3, 1) == 0xFFFE && reg(d, 4, 1) == kNoContract);
  }
  {
    UserDeals d;  // id 0 in a round: live, found, closed through the slot like any other id
    const uint16_t z = reg(d, 1, 2);
    CHECK(z == 0 && find_contract(d.station, 0) && status_of(d, 0) == 2);
    DealsReport r;
    on_slot_closed(d, neg({z}), kToday, kToday, &r);
    CHECK(!find_contract(d.station, 0) && r.station_messages.size() == 2 && r.station_messages[1].second == 0);
    CHECK(d.station.free_ids == std::vector<uint16_t>{0} && reg(d, 5, 1) == 0);
  }
  {
    World w;  // save / load: an empty registry keeps its sentinel (next id 0); id 0 live, and id 0 first on the free list, survive
    w.year = 2021; w.date = kToday; w.day = day_of_year(w.date);
    CHECK(load_world(save_career(w)).world.deals.station.max_id == kNoContract);
    const uint16_t z = reg(w.deals, 1, 5), o = reg(w.deals, 2, 5), t = reg(w.deals, 3, 1);
    CHECK(z == 0 && o == 1 && t == 2);
    WorldSave a = load_world(save_career(w));
    CHECK(status_of(a.world.deals, 0) == 5 && a.world.deals.station.max_id == 2 && reg(a.world.deals, 9, 1) == 3);
    CHECK(unregister_contract(w.deals.station, 0) && unregister_contract(w.deals.station, 2));
    WorldSave b = load_world(save_career(w));
    CHECK(b.world.deals.station.free_ids == (std::vector<uint16_t>{0, 2}));
    CHECK(reg(b.world.deals, 10, 1) == 0 && reg(b.world.deals, 11, 1) == 2 && reg(b.world.deals, 12, 1) == 3);
  }
  // A released contract is dead for every round that named it, also once its number belongs to another contract (play test of 27 December
  // 2026: settled talks with two rounds showed the name of the player of the next offer).
  {
    UserDeals d;
    const uint16_t first = reg(d, 10, 1), last = reg(d, 10, 4), other = reg(d, 11, 1);
    d.lists[0] = {{{neg({first, last})}}, {{neg({other})}}};
    CHECK(slot_subject(d.station, d.lists[0][0]) == 10u);
    CHECK(release_contract(d, first) && slot_subject(d.station, d.lists[0][0]) == 10u && reg(d, 12, 1) == first);
    CHECK(slot_subject(d.station, d.lists[0][0]) == 10u && negotiation_identity(d.station, d.lists[0][0].negotiations[0])->id == last);
    CHECK(slot_subject(d.station, d.lists[0][1]) == 11u && d.lists[0][1].negotiations[0].rounds[0].contract == other);
    CHECK(close_slot(d, 0, 0, true, kToday) && find_contract(d.station, first) && !find_contract(d.station, last));  // the new contract stays
  }
  // Slot closed: every round's contract, unique; now when the date is today or invalid, else deferred and fired on its date.
  {
    UserDeals d;
    const uint16_t a = reg(d, 1, 2), b = reg(d, 1, 2), c = reg(d, 1, 2);
    Negotiation n = neg({a, b, a});  // the first contract twice: unique
    n.rounds.push_back({c, 1, kDateInvalid, kDateInvalid});
    DealsReport r;
    on_slot_closed(d, n, kToday, kToday, &r);
    CHECK(d.station.contracts.empty() && d.station.deferred.empty() && r.station_messages.size() == 4);  // 0x10C000E + three unregisters
    const uint16_t e = reg(d, 2, 2), f = reg(d, 2, 2);
    on_slot_closed(d, neg({e, f}), kDateInvalid, kToday);
    CHECK(d.station.contracts.empty());
    const uint16_t g = reg(d, 3, 2), h = reg(d, 3, 2);
    on_slot_closed(d, neg({g, h}), kTomorrow, kToday);
    CHECK(d.station.contracts.size() == 2 && d.station.deferred.size() == 1 && d.station.deferred[0].ids.size() == 2);
    station_daily_step(d, kToday);  // before its date: nothing
    CHECK(d.station.contracts.size() == 2 && d.station.deferred.size() == 1);
    station_daily_step(d, kTomorrow);  // on its date
    CHECK(d.station.contracts.empty() && d.station.deferred.empty());
  }
  // V5-1 (ContractStation_DailyPass 0x140F59140): the activation's releases come first, then ContractStation_ProcessDeferred releases the
  // entries due on or before the stop in ascending contract id (the map key), whatever their insertion order; an entry dated tomorrow
  // waits for the next stop even when that stop is eight days later (probe 103 run A: dated 2/9, released 9/9). Save / resume with the
  // entries pending gives the same releases.
  {
    World w;
    w.year = 2021; w.date = kToday; w.day = day_of_year(w.date);
    UserDeals& d = w.deals;
    const uint16_t a = reg(d, 1, 2), b = reg(d, 2, 2), c = reg(d, 3, 7);  // c: status 7, released by the activation scan
    on_slot_closed(d, neg({b}), kTomorrow, kToday);  // the larger id deferred first
    on_slot_closed(d, neg({a}), kTomorrow, kToday);
    CHECK(d.station.deferred.size() == 2 && a < b && b < c);
    WorldSave saved = load_world(save_career(w));
    const uint32_t stop = make_date(2021, 8, 18);
    for (UserDeals* x : {&d, &saved.world.deals}) {
      DealsReport r;
      station_daily_step(*x, stop, nullptr, nullptr, &r);
      std::vector<uint16_t> order;
      for (const auto& [msg, id] : r.station_messages) if (msg == kMsgUnregistered) order.push_back(id);
      CHECK(order == (std::vector<uint16_t>{c, a, b}));
      CHECK(x->station.contracts.empty() && x->station.deferred.empty());
    }
  }
  // CloseSlot: out of range false; flag 1 = today (unregistered now), flag 0 = today + 1 (status 2, deferred); the slot is emptied, kept.
  {
    UserDeals d;
    CHECK(!close_slot(d, 1, 0, true, kToday) && !close_slot(d, 3, 0, true, kToday));
    const uint16_t a = one(d, 1, 1, kDateInvalid, kDateInvalid), b = one(d, 2, 1, kDateInvalid, kDateInvalid);
    CHECK(close_slot(d, 1, 0, true, kToday) && !find_contract(d.station, a) && slots(d, 1) == 2 && nego(d, 1, 0) == 0);
    CHECK(close_slot(d, 1, 1, false, kToday) && status_of(d, b) == 2 && d.station.deferred.size() == 1 && d.station.deferred[0].date == kTomorrow);
    CHECK(slots(d, 1) == 2 && nego(d, 1, 1) == 0);
    // a negotiation whose last round's contract is gone is not closed and registers nothing
    UserDeals e;
    const uint16_t x = reg(e, 5, 1, kContractTeam), y = reg(e, 5, 1, kContractTeam);
    CHECK(add_negotiation(e, 1, neg({x, y})) == AddResult::Appended);
    unregister_contract(e.station, y);
    CHECK(close_slot(e, 1, 0, false, kToday) && status_of(e, x) == 1 && e.station.deferred.empty());
  }
  // Daily step: E is strict on date A.
  {
    UserDeals d;
    const uint16_t a = pc_slot(d, 1, 2, kToday, kDateInvalid);  // date A == today
    DealsReport r;
    tracker_daily_step(d, kToday, false, &r);
    CHECK(slots(d, 1) == 1 && status_of(d, a) == 2 && r.handle_set_removals.empty() && r.manager_messages.empty());
    tracker_daily_step(d, kTomorrow, false, &r);  // today > date A
    CHECK(slots(d, 1) == 0 && r.handle_set_removals == std::vector<uint64_t>{1} && r.manager_messages.empty());
    CHECK(d.station.deferred.size() == 1 && d.station.deferred[0].date == make_date(2021, 8, 12));
  }
  // D is strict on date B; A blocks D.
  {
    UserDeals d;
    const uint16_t a = one(d, 1, 1, kDateInvalid, kToday);  // date B == today
    DealsReport r;
    tracker_daily_step(d, kToday, false, &r);
    CHECK(slots(d, 1) == 1 && status_of(d, a) == 1 && r.manager_messages.empty());
    tracker_daily_step(d, kTomorrow, false, &r);
    CHECK(slots(d, 1) == 0 && status_of(d, a) == 2 && has_msg(r, 118, 1) && r.manager_messages.size() == 1);
    UserDeals e;
    const uint16_t ag = one(e, 2, 4, kDateInvalid, kYesterday);  // agreed: D does not close
    DealsReport r2;
    tracker_daily_step(e, kToday, false, &r2);
    CHECK(slots(e, 1) == 1 && status_of(e, ag) == 4 && r2.manager_messages.empty());
    // D reads the last round's date B only: an earlier round's lapsed date B does not close.
    UserDeals f;
    const uint16_t r1 = reg(f, 3, 1, kContractTeam), r2id = reg(f, 3, 1, kContractTeam);
    Negotiation two;
    two.rounds.push_back({r1, 1, kDateInvalid, kYesterday});
    two.rounds.push_back({r2id, 1, kDateInvalid, kTomorrow});
    CHECK(add_negotiation(f, 1, two) == AddResult::Appended);
    DealsReport r3;
    tracker_daily_step(f, kToday, false, &r3);
    CHECK(slots(f, 1) == 1 && status_of(f, r2id) == 1 && r3.manager_messages.empty());
  }
  // R beats E beats D; A blocks D but not E (a list-0 slot holding two negotiations).
  {
    UserDeals d;
    const uint16_t team = reg(d, 500, 1, kContractTeam, kDateInvalid, {1, 2, 3});
    d.lists[0].push_back({{neg({team})}});  // list 0 slots start from a team contract
    const uint16_t inforce = reg(d, 1, 5), expired = reg(d, 2, 2);
    CHECK(add_negotiation(d, 0, neg({inforce}, kDateInvalid, kYesterday)) == AddResult::Joined);
    CHECK(add_negotiation(d, 0, neg({expired}, kYesterday, kYesterday)) == AddResult::Joined);
    DealsReport r;
    tracker_daily_step(d, kToday, false, &r);  // R: the slot is emptied, no status change, no message
    CHECK(slots(d, 0) == 0 && status_of(d, expired) == 2 && status_of(d, inforce) == 5 && r.manager_messages.empty() &&
          r.handle_set_removals.empty() && d.station.deferred.empty());
  }
  {
    UserDeals d;  // E beats D: status 2 past date A, and date B lapsed: closed without message 118
    const uint16_t a = pc_slot(d, 1, 2, kYesterday, kYesterday);
    DealsReport r;
    tracker_daily_step(d, kToday, false, &r);
    CHECK(slots(d, 1) == 0 && status_of(d, a) == 2 && r.manager_messages.empty() && r.handle_set_removals.size() == 1);
  }
  {
    UserDeals d;  // A blocks D but not E: one slot, an agreed negotiation (lapsed) and an expired status-2 one
    const uint16_t team = reg(d, 500, 1, kContractTeam, kDateInvalid, {1, 2});
    d.lists[0].push_back({{neg({team})}});
    const uint16_t agreed = reg(d, 1, 4), expired = reg(d, 2, 2);
    CHECK(add_negotiation(d, 0, neg({agreed}, kDateInvalid, kYesterday)) == AddResult::Joined);
    DealsReport r;
    tracker_daily_step(d, kToday, false, &r);
    CHECK(slots(d, 0) == 1 && nego(d, 0, 0) == 2);  // A alone: D is blocked
    CHECK(add_negotiation(d, 0, neg({expired}, kYesterday)) == AddResult::Joined);
    tracker_daily_step(d, kToday, false, &r);  // E: the whole slot closes
    CHECK(slots(d, 0) == 0 && status_of(d, expired) == 2 && r.manager_messages.empty());
  }
  // Compaction only after the whole list: two adjacent lapsed slots both close (indices stable), the third stays.
  {
    UserDeals d;
    one(d, 1, 1, kDateInvalid, kYesterday);
    one(d, 2, 1, kDateInvalid, kYesterday);
    const uint16_t keep = one(d, 3, 1, kDateInvalid, kDateInvalid);
    DealsReport r;
    tracker_daily_step(d, kToday, false, &r);
    CHECK(slots(d, 1) == 1 && status_of(d, keep) == 1 && r.manager_messages.size() == 2);
  }
  // Message 109: only on a day with event 31 after at least one 118.
  {
    for (bool ev : {false, true}) {
      UserDeals d;
      one(d, 1, 1, kDateInvalid, kYesterday);
      DealsReport r;
      tracker_daily_step(d, kToday, ev, &r);
      CHECK(has_msg(r, 118, 1) && has_msg(r, 109, 0) == ev);
    }
    UserDeals d;
    DealsReport r;
    tracker_daily_step(d, kToday, true, &r);  // empty tracker: nothing, event or not
    CHECK(r.manager_messages.empty() && d.empty());
  }
  // Unregister covers every round: a two-round negotiation closed by the step loses both contracts on the deferred day.
  {
    UserDeals d;
    const uint16_t a = reg(d, 1, 1, kContractTeam), b = reg(d, 1, 1, kContractTeam);
    CHECK(add_negotiation(d, 1, neg({a, b}, kDateInvalid, kYesterday)) == AddResult::Appended);
    tracker_daily_step(d, kToday, false);
    CHECK(d.station.contracts.size() == 2 && status_of(d, b) == 2 && d.station.deferred.size() == 1);
    station_daily_step(d, kToday);
    CHECK(d.station.contracts.size() == 2);
    station_daily_step(d, kTomorrow);
    CHECK(d.station.contracts.empty() && d.station.deferred.empty());
  }
  // Station activation: status 4 on its date (== today) activates and is reported, stays registered; a later date or no date does not;
  // status 7 is unregistered after the pass.
  {
    UserDeals d;
    const uint16_t now = reg(d, 1, 4, kContractPlayer, kToday), later = reg(d, 2, 4, kContractPlayer, kTomorrow);
    const uint16_t undated = reg(d, 3, 4), ended = reg(d, 4, 7), past = reg(d, 5, 4, kContractPlayer, kYesterday);
    DealsReport r;
    station_daily_step(d, kToday, nullptr, nullptr, &r);
    CHECK(status_of(d, now) == 5 && status_of(d, past) == 5 && status_of(d, later) == 4 && status_of(d, undated) == 4 && !find_contract(d.station, ended));
    CHECK(r.apply_requests == (std::vector<uint16_t>{now, past}));
    DealsReport r2;
    station_daily_step(d, kToday, nullptr, nullptr, &r2);
    CHECK(r2.apply_requests.empty());  // reported once
  }
  // Add-or-update. Same subject = the same identity contract (the first live round's handle, Negotiation_SameSubject 0x140F77B80,
  // decompile session 123); another contract about the same player is a new negotiation.
  {
    UserDeals d;
    const uint16_t p = reg(d, 7, 1, kContractTeam);
    CHECK(add_negotiation(d, 1, neg({p}, kToday)) == AddResult::Appended);
    const uint16_t p2 = reg(d, 7, 1, kContractTeam);  // same player, another contract: its own slot
    CHECK(add_negotiation(d, 1, neg({p2}, kToday)) == AddResult::Appended && slots(d, 1) == 2);
    CHECK(add_negotiation(d, 1, neg({p, p2}, kTomorrow)) == AddResult::Replaced && slots(d, 1) == 2 && d.lists[1][0].negotiations[0].rounds[0].date_a == kTomorrow);
    const uint16_t team = reg(d, 500, 1, kContractTeam, kDateInvalid, {7, 8});
    d.lists[0].push_back({{neg({team})}});
    CHECK(add_negotiation(d, 0, neg({p}, kYesterday)) == AddResult::Replaced && slots(d, 0) == 1 && nego(d, 0, 0) == 1);  // found in list 1
    CHECK(d.lists[1][0].negotiations[0].rounds[0].date_a == kYesterday);
    const uint16_t q = reg(d, 8, 1), z = reg(d, 9, 1);
    CHECK(add_negotiation(d, 0, neg({q})) == AddResult::Joined && nego(d, 0, 0) == 2);
    CHECK(add_negotiation(d, 0, neg({z})) == AddResult::NoSlot);
    CHECK(add_negotiation(d, 2, neg({z})) == AddResult::NoSlot && slots(d, 2) == 0);  // list 2: replace only (stage 2b reading)
    CHECK(add_negotiation(d, 3, neg({z})) == AddResult::Unsupported && slots(d, 2) == 0);
    CHECK(add_negotiation(d, 1, neg({kNoContract})) == AddResult::NoSubject);
    // list 1 drops a PlayerContract with no same-subject negotiation and reports message 46 for an appended TeamContract only
    DealsReport r46;
    CHECK(add_negotiation(d, 1, neg({reg(d, 40, 1)}), &r46) == AddResult::NoSlot && slots(d, 1) == 2 && r46.manager_messages.empty());
    const uint16_t t46 = reg(d, 41, 1, kContractTeam);
    CHECK(add_negotiation(d, 1, neg({t46}), &r46) == AddResult::Appended && slots(d, 1) == 3 && has_msg(r46, kManagerMsgIncomingOffer, t46));
    // the given list is searched first: a negotiation on the same contract in lists 0 and 1 is replaced in list 0 when asked through list 0
    UserDeals e;
    const uint16_t t2 = reg(e, 500, 1, kContractTeam, kDateInvalid, {7});
    e.lists[0].push_back({{neg({t2})}});
    const uint16_t a0 = reg(e, 7, 1);
    e.lists[0][0].negotiations.push_back(neg({a0}, kToday));
    e.lists[1].push_back({{neg({a0}, kToday)}});
    CHECK(add_negotiation(e, 0, neg({a0}, kTomorrow)) == AddResult::Replaced);
    CHECK(e.lists[0][0].negotiations[1].rounds[0].date_a == kTomorrow && e.lists[1][0].negotiations[0].rounds[0].date_a == kToday);
    // another contract about the same player joins the TeamContract slot that covers him (list 0), it does not replace
    CHECK(add_negotiation(e, 0, neg({reg(e, 7, 1)}, kTomorrow)) == AddResult::Joined && e.lists[0][0].negotiations.size() == 3);
  }

  // C2: world hash, save and continuation.
  {
    World w;
    w.year = 2021; w.date = make_date(2021, 8, 5); w.day = day_of_year(w.date);
    for (int64_t n = day_number(make_date(w.year, 1, 1)); n < day_number(make_date(w.year + 1, 1, 1)); ++n) calendar_add(w, kCalendarEventSlotsClosed, date_from_day_number(n));  // an event every day of the year: every day is a stop, and the event-31 test is true
    pes::competition::Xorshift128 rng;
    rng.s = {7, 8, 9, 10};
    const auto empty_hash = world_state::snapshot(w, rng);
    Contract team; team.kind = kContractTeam; team.subject = 500; team.members = {1, 2, 3, 4};
    const uint16_t tc = register_contract(w.deals.station, team, 1);
    w.deals.lists[0].push_back({{neg({tc}, kDateInvalid, kDateInvalid)}});
    uint16_t id[6];
    for (int i = 0; i < 6; ++i) id[i] = reg(w.deals, 1 + uint64_t(i), 1, i == 3 ? kContractPlayer : kContractTeam);  // list 1: TeamContracts
    CHECK(add_negotiation(w.deals, 1, neg({id[0]}, kDateInvalid, make_date(2021, 8, 6))) == AddResult::Appended);  // lapses on 7 Aug
    CHECK(add_negotiation(w.deals, 1, neg({id[1], id[2]}, kDateInvalid, make_date(2021, 8, 6))) == AddResult::Appended);
    CHECK(add_negotiation(w.deals, 0, neg({id[3]}, kDateInvalid, make_date(2021, 8, 9))) == AddResult::Joined);  // 10 Aug
    CHECK(add_negotiation(w.deals, 1, neg({id[4]}, kDateInvalid, make_date(2021, 8, 20))) == AddResult::Appended);
    for (Contract& c : w.deals.station.contracts)
      if (c.id == id[5]) { c.status = 4; c.status_date = make_date(2021, 8, 9); }  // activates on its date
    CHECK(!w.deals.empty());
    const auto full_hash = world_state::snapshot(w, rng);
    CHECK(full_hash != empty_hash && full_hash.size() == empty_hash.size() + 3 && empty_hash.size() > 0);
    bool comps = false;
    for (auto& [k, v] : full_hash) comps = comps || k == "user_tracker";
    CHECK(comps);

    MlTables tables;
    MlOptions opt;
    auto step = [&](World& x, pes::competition::Xorshift128& g, int n) { for (int i = 0; i < n; ++i) run_day(x, tables, g, nullptr, opt); };
    {  // the pass of a date runs in the step that reaches it: the talks that lapse on 7 Aug are closed on that stop
      World d = w;
      pes::competition::Xorshift128 rd = rng;
      step(d, rd, 1);
      CHECK(slots(d.deals, 1) == slots(w.deals, 1));
      step(d, rd, 1);
      CHECK(d.date == make_date(2021, 8, 7) && slots(d.deals, 1) == slots(w.deals, 1) - 2);
    }
    World straight = w;
    pes::competition::Xorshift128 rs = rng;
    step(straight, rs, 4);  // 5 -> 9 Aug: the 7 Aug stop closes two slots (deferred to 8 Aug), the 8 Aug stop unregisters them
    const auto mid_hash = world_state::snapshot(straight, rs);
    CHECK(mid_hash != full_hash && straight.deals.station.deferred.empty() && slots(straight.deals, 1) == 1);
    step(straight, rs, 3);  // to 12 Aug: the list-0 lapse, activation on 9 Aug
    const auto end_hash = world_state::snapshot(straight, rs);
    CHECK(slots(straight.deals, 0) == 0 && straight.deals.station.contracts.size() >= 2);

    for (bool career : {false, true}) {
      World a = w;
      pes::competition::Xorshift128 ra = rng;
      step(a, ra, 2);
      const auto bytes = career ? save_career(a) : save_session(a, ra, nullptr);
      WorldSave ld = load_world(bytes);
      CHECK(world_state::snapshot(ld.world, ra) == world_state::snapshot(a, ra));
      CHECK((career ? save_career(ld.world) : save_session(ld.world, ra, nullptr)) == bytes);
      step(ld.world, ra, 5);  // 2 + 5 = 7 days, as the uninterrupted run
      CHECK(world_state::snapshot(ld.world, ra) == end_hash);
    }
    // Stage 2a: one 7-day step (stops only on 5 and 12 Aug) runs the tracker on every passed date like seven 1-day steps (same lists,
    // the same slot-close messages and 118 reports in the same order; 109 needs event 31, which only the daily world has on passed dates).
    // The station block runs on stops only (V5-1): ContractStation_DailyPass (0x140F59140) is reached from ML_DayStep_Outer's tail
    // (0x1413007D0), which returns early on the days a multi-day advance passes (decompile, session 136); ContractStation_ProcessDeferred
    // (0x140F57460) walks the deferred std::map in key order, so due entries go in ascending contract id (decompile, session 137). Game
    // behaviour: probe 103 run A deferred a TeamContract on 1/9 dated 2/9 and released it on 9/9, with ten ids released that day in
    // ascending order. So the contracts the passed dates deferred are released together at the stop the step reaches; the daily world
    // released them on their dates.
    {
      auto deals_of = [](const World& x, const pes::competition::Xorshift128& g, bool station) {
        auto all = world_state::snapshot(x, g);
        decltype(all) out;
        for (auto& e : all)
          if (e.first.rfind("user_", 0) == 0 && (station || (e.first != "user_station" && e.first != "user_deferred"))) out.push_back(e);
        return out;
      };
      auto events_of = [](const DayReport& rep, std::vector<std::pair<uint32_t, int>>& st, std::vector<std::pair<uint32_t, int>>& mg) {
        for (auto& [m, a] : rep.deals.station_messages) st.push_back({m, int(a)});
        for (auto& [m, a] : rep.deals.manager_messages) if (m == 118) mg.push_back({m, a});
      };
      auto only = [](const std::vector<std::pair<uint32_t, int>>& v, uint32_t msg) {
        std::vector<int> out;
        for (auto& [m, a] : v) if (m == msg) out.push_back(a);
        return out;
      };
      World daily = w, sparse = w;
      sparse.calendar.assign(365, CalendarRow{});
      calendar_add(sparse, kCalendarEventSlotsClosed, make_date(2021, 8, 5));
      calendar_add(sparse, kCalendarEventSlotsClosed, make_date(2021, 8, 12));
      calendar_add(sparse, kCalendarEventSlotsClosed, make_date(2021, 8, 13));
      pes::competition::Xorshift128 rd = rng, rsp = rng;
      std::vector<std::pair<uint32_t, int>> st_d, mg_d, st_s, mg_s;
      for (int i = 0; i < 7; ++i) { DayReport rep; run_day(daily, tables, rd, &rep, opt); events_of(rep, st_d, mg_d); }
      DayReport rep;
      run_day(sparse, tables, rsp, &rep, opt);
      events_of(rep, st_s, mg_s);
      CHECK(rep.days_passed == 7 && sparse.date == daily.date && daily.date == make_date(2021, 8, 12));
      CHECK(deals_of(sparse, rsp, false) == deals_of(daily, rd, false));  // the station's contract had one pass here, four there
      CHECK(only(st_s, kMsgSlotClosed) == only(st_d, kMsgSlotClosed) && mg_s == mg_d && !mg_d.empty());
      // The stop it reaches releases what the passed dates deferred, in ascending id (probe 103 run A: closed on 1/9 for 2/9, released at the stop of 9/9).
      std::vector<int> released = only(st_d, kMsgUnregistered);
      std::sort(released.begin(), released.end());
      CHECK(!released.empty() && only(st_s, kMsgUnregistered) == released && sparse.deals.station.deferred.empty());
    }
    std::vector<uint8_t> old = save_career(w);
    old[8] = uint8_t(kWorldSaveVersion - 1);  // the version word follows the 8-byte magic
    bool refused = false;
    try { (void)load_world(old); } catch (const std::runtime_error&) { refused = true; }
    CHECK(refused);
    // A run with the tracker never filled draws and changes nothing the hash holds.
    World quiet;
    quiet.year = 2021; quiet.date = w.date; quiet.day = w.day; quiet.calendar = w.calendar;
    pes::competition::Xorshift128 rq = rng;
    const auto before = world_state::snapshot(quiet, rq);
    DayReport rep;
    run_day(quiet, tables, rq, &rep, opt);
    CHECK(rep.deals.manager_messages.empty() && rep.deals.station_messages.empty() && quiet.deals.empty());
    World quiet2 = quiet;
    CHECK(world_state::snapshot(quiet2, rq) == world_state::snapshot(quiet, rq) && before.size() == world_state::snapshot(quiet, rq).size());
  }

  // P98. Persistence of a probe-98-shaped state (FINDINGS "session 103": the game keeps every pending user-club negotiation, its
  // station ids, statuses and rounds across a save and load). The port's save design is tested, not the game's format. Criteria:
  //  P1 save (career and session) then load gives the same state hash and re-saves to the same bytes;
  //  P2 the next registered id after the load equals the uninterrupted run's and collides with no live id (free-list order kept);
  //  P3 resumed at several cuts and run on, the day reports (station and manager messages, apply requests, handle-set changes) and
  //     the final state hash equal the uninterrupted run's.
  // Fixture: lists 0 (two negotiations joined in one team slot), 1 (multi-round, one superseded round), 2 (a renewal with terms and
  // options), squad contracts in force (5), refused (3), an agreed contract that activates after the cut (4), a pending deferred
  // unregistration and a free list in non-monotonic order. The career save holds no generator; resuming with the caller's generator is
  // the port's design, not an observation of the game (whether the game saves its generator is not read).
  {
    World w;
    w.year = 2022; w.date = make_date(2022, 8, 29); w.day = day_of_year(w.date);
    for (int64_t n = day_number(make_date(w.year, 1, 1)); n < day_number(make_date(w.year + 1, 1, 1)); ++n) calendar_add(w, kCalendarEventSlotsClosed, date_from_day_number(n));
    pes::competition::Xorshift128 rng;
    rng.s = {11, 12, 13, 14};
    UserDeals& d = w.deals;
    for (uint64_t p = 100; p < 128; ++p) reg(d, p, 5);  // the squad's contracts in force
    for (uint64_t p = 200; p < 206; ++p) reg(d, p, 3);  // refused offers still registered
    for (uint16_t id : {uint16_t(31), uint16_t(4), uint16_t(17), uint16_t(9)}) CHECK(unregister_contract(d.station, id));
    CHECK(d.station.free_ids.size() == 4);
    const uint16_t agreed = reg(d, 300, 4, kContractPlayer, make_date(2022, 9, 2));  // activates on 2 September, after the early cuts
    Contract team; team.kind = kContractTeam; team.subject = 900; team.members = {410, 411};
    const uint16_t tc = register_contract(d.station, team, 1);
    d.lists[0].push_back({{neg({tc}, kDateInvalid, make_date(2022, 8, 31))}});
    CHECK(add_negotiation(d, 0, neg({reg(d, 410, 1)}, make_date(2022, 8, 29), make_date(2022, 8, 31))) == AddResult::Joined);
    CHECK(add_negotiation(d, 0, neg({reg(d, 411, 1)}, make_date(2022, 8, 29), make_date(2022, 8, 31))) == AddResult::Joined);
    for (uint64_t p = 500; p < 505; ++p) {  // list 1: two or three rounds, the first one superseded (status 7) on odd players
      const uint16_t r1 = reg(d, p, p % 2 ? 7 : 1, kContractTeam), r2 = reg(d, p, 1, kContractTeam);
      Negotiation n = neg({r1, r2}, make_date(2022, 8, 20 + int(p - 500)), make_date(2022, 9, 1 + int(p - 500) * 2));
      if (p == 502) n.rounds.push_back({reg(d, p, 2, kContractTeam), 2, make_date(2022, 8, 30), make_date(2022, 9, 3)});
      CHECK(add_negotiation(d, 1, std::move(n)) == AddResult::Appended);
    }
    Contract renewal; renewal.subject = 128; renewal.end = make_date(2027, 8, 31); renewal.wage = 268675; renewal.options = {1, 0, 5, 2};
    const uint16_t rn = register_contract(d.station, renewal, 1);
    d.lists[2].push_back({{neg({rn}, make_date(2022, 8, 29), make_date(2022, 8, 31))}});
    d.entry_state[3] = 1;
    CHECK(close_slot(d, 1, 0, false, w.date));  // a deferred unregistration pending for tomorrow
    CHECK(!d.station.deferred.empty() && find_contract(d.station, agreed) && find_contract(d.station, rn)->options[2] == 5);

    MlTables tables;
    MlOptions opt;
    auto report_text = [](const DayReport& rep) {
      std::string s;
      for (auto& [m, a] : rep.deals.station_messages) s += "S" + std::to_string(m) + ":" + std::to_string(a) + " ";
      for (auto& [m, a] : rep.deals.manager_messages) s += "M" + std::to_string(m) + ":" + std::to_string(a) + " ";
      for (uint16_t id : rep.deals.apply_requests) s += "A" + std::to_string(id) + " ";
      for (uint64_t p : rep.deals.handle_set_removals) s += "R" + std::to_string(p) + " ";
      for (uint64_t p : rep.deals.handle_set_adds) s += "H" + std::to_string(p) + " ";
      return s + "|";
    };
    auto run = [&](World& x, pes::competition::Xorshift128& g, int n, std::string* log) {
      for (int i = 0; i < n; ++i) { DayReport rep; run_day(x, tables, g, &rep, opt); if (log) *log += report_text(rep); }
    };
    constexpr int kDays = 10;
    World straight = w;
    pes::competition::Xorshift128 rs = rng;
    std::string straight_log;
    std::vector<std::string> logs_at;  // straight log length after i days
    std::vector<uint16_t> next_id_at;  // id the next registration would get after i days
    logs_at.push_back(straight_log);
    for (int i = 0; i < kDays; ++i) {
      { ContractStation probe = straight.deals.station; next_id_at.push_back(register_contract(probe, Contract{}, 1)); }
      run(straight, rs, 1, &straight_log);
      logs_at.push_back(straight_log);
    }
    const auto want = world_state::snapshot(straight, rs);
    CHECK(straight_log.find("S" + std::to_string(kMsgUnregistered)) != std::string::npos);  // the run exercises the deferred removal
    CHECK(straight_log.find("A" + std::to_string(agreed)) != std::string::npos);            // and the activation after the cuts
    for (int cut : {0, 1, 3, 6}) {
      for (bool career : {false, true}) {
        World a = w;
        pes::competition::Xorshift128 ra = rng;
        run(a, ra, cut, nullptr);
        const auto bytes = career ? save_career(a) : save_session(a, ra, nullptr);
        WorldSave ld = load_world(bytes);
        CHECK(world_state::snapshot(ld.world, ra) == world_state::snapshot(a, ra));                         // P1
        CHECK((career ? save_career(ld.world) : save_session(ld.world, ra, nullptr)) == bytes);
        CHECK(ld.world.deals.station.free_ids == a.deals.station.free_ids);
        {
          ContractStation probe = ld.world.deals.station;                                                    // P2
          const uint16_t id = register_contract(probe, Contract{}, 1);
          CHECK(id == next_id_at[size_t(cut)] && id != kNoContract);
          int same = 0;
          for (const Contract& c : probe.contracts) same += c.id == id;
          CHECK(same == 1);
        }
        std::string log = logs_at[size_t(cut)];                                                              // P3
        run(ld.world, ra, kDays - cut, &log);
        CHECK(log == straight_log);
        CHECK(world_state::snapshot(ld.world, ra) == want);
      }
    }
  }

  // slot_round_contract (0x140EE3CE0, session 129 consolidation): back 0 is the LAST round's live contract, not the identity (first) round;
  // kContractAnyKind accepts any kind; a dead last round skips the negotiation.
  {
    UserDeals d;
    const uint16_t tc1 = reg(d, 7, 1, kContractTeam, kDateInvalid, {11});
    const uint16_t tc2 = reg(d, 7, 1, kContractTeam, kDateInvalid, {12});
    const uint16_t pc = reg(d, 7, 1, kContractPlayer);
    TrackerSlot slot{{neg({tc1, tc2})}};
    const Contract* c = slot_round_contract(d.station, slot, kContractTeam, 0);
    CHECK(c && c->id == tc2 && c->members == std::vector<uint64_t>{12});
    CHECK(slot_round_contract(d.station, slot, kContractTeam, 1) && slot_round_contract(d.station, slot, kContractTeam, 1)->id == tc1);
    TrackerSlot pslot{{neg({pc})}};
    CHECK(!slot_round_contract(d.station, pslot, kContractTeam, 0));
    CHECK(slot_round_contract(d.station, pslot, kContractAnyKind, 0) && slot_round_contract(d.station, pslot, kContractAnyKind, 0)->id == pc);
    CHECK(unregister_contract(d.station, tc2));
    CHECK(!slot_round_contract(d.station, slot, kContractTeam, 0));  // the last round is dead: no fallback to the first
  }

  // negotiated_players (UserClub_Tracker_HasPlayerWithStatus with 1, 3, 4): every list, the last round only, exchange players too.
  {
    UserDeals d;
    const auto last = [&](size_t list, std::vector<uint16_t> ids) { d.lists[list].push_back({{neg(std::move(ids))}}); };
    last(0, {reg(d, 10, 1)});
    last(1, {reg(d, 11, 3)});
    last(2, {reg(d, 12, 4)});
    last(0, {reg(d, 13, 2)});                 // refused
    last(0, {reg(d, 14, 5)});                 // applied
    last(0, {reg(d, 15, 1), reg(d, 16, 2)});  // only the last round counts
    const uint16_t team = reg(d, 0x100, 1, kContractTeam, kDateInvalid, {18, 19});
    for (Contract& c : d.station.contracts) if (c.id == team) c.player = 17;
    last(0, {team});
    const uint16_t gone = reg(d, 20, 1);
    last(0, {gone});
    CHECK(unregister_contract(d.station, gone));
    d.lists[0].push_back({{Negotiation{}}});
    std::vector<uint32_t> got = negotiated_players(d);
    std::sort(got.begin(), got.end());
    CHECK((got == std::vector<uint32_t>{10, 11, 12, 17, 18, 19}));
  }

  std::printf("%s\n", fails ? "FAILED" : "user_tracker ok");
  return fails ? 1 : 0;
}
