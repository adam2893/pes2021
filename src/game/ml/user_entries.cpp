#include "ml/user_entries.h"

#include <optional>

#include "ml/user_offer.h"
#include "ml/user_renewal.h"
#include "ml/user_tracker.h"

namespace pes::ml {

namespace {

uint32_t record_date(uint32_t loan_end) { return loan_end == 0 ? kDateInvalid : loan_end; }  // the World keeps 0 for the game's invalid date

uint32_t status_date_of(const std::vector<uint32_t>& record_168, uint32_t player, std::vector<std::string>* issues) {
  if (player < record_168.size()) return record_168[player];
  if (issues) issues->push_back("setup entries: record +0x168 of player " + std::to_string(player) + " unknown; the status date is left invalid");
  return kDateInvalid;
}

// The entry PlayerContract (0x140F77E10) as the pass fills it: header +8 the user club, payload +0 the player, +0xC the wage, +8 `end`,
// +0x10 Finance_Player_OfferValue when record +0x144 bit 30 is set (else the constructor's 0), header +0xC record +0x168.
Contract entry_contract(const World& w, const MlTables& t, uint32_t player, uint32_t user, uint32_t end, uint32_t status_date) {
  const Player& p = w.players[player];
  Contract c;
  c.kind = kContractPlayer;
  c.subject = player;
  c.buyer = user;
  c.end = end;
  c.wage = p.wage;
  if (has_offer_value_flag(p)) c.offer_value = offer_value(w, t, player, user);
  c.status_date = status_date;
  return c;
}

// A loan TeamContract (0x140F41420): header +8 `buyer`, payload +0 `seller`, +4 the player, +0x14 the loan date, header +0xC +0x168.
Contract loan_contract(uint32_t player, uint32_t buyer, uint32_t seller, uint32_t loan_date, uint32_t status_date) {
  Contract c;
  c.kind = kContractTeam;
  c.subject = seller;
  c.buyer = buyer;
  c.player = player;
  c.loan_date = loan_date;
  c.status_date = status_date;
  return c;
}

// Posting 0x10C0004: ContractStation_HandleMessage registers the contract with status 5 (synchronously).
ContractRef post_registration(World& w, Contract c, std::vector<std::string>* issues) {
  const uint16_t id = register_contract(w.deals.station, std::move(c), 5);
  if (id == kNoContract) {
    if (issues) issues->push_back("setup entries: the contract station has no free id; a contract was not registered");
    return {};
  }
  return reference(*find_contract(w.deals.station, id));
}

}  // namespace

void create_setup_entries(World& w, const MlTables& t, const std::vector<uint32_t>& record_168, std::vector<std::string>* issues) {
  const Team* user_team = w.user_team();
  if (!user_team) {
    if (issues) issues->push_back("setup entries: no user club");
    return;
  }
  const uint32_t user = user_team->handle;
  UserDeals& d = w.deals;
  // 1. The user squad in roster order (team record +332, count +1062 & 0x7F), players without a live entry.
  const std::vector<uint32_t> roster = user_team->roster;
  for (uint32_t i : roster) {
    if (i >= w.players.size() || find_entry(d, i)) continue;
    const Player& p = w.players[i];
    const uint32_t status_date = status_date_of(record_168, i, issues);
    if (on_loan(p)) {  // loaned in: the station's loan TeamContract (buyer user, seller +0x160), else a new one
      if (const Contract* tc = find_loan_contract(d.station, i, user, p.loan_owner)) {
        d.loaned_in.push_back(reference(*tc));
        continue;
      }
      const ContractRef ref = post_registration(w, loan_contract(i, user, p.loan_owner, record_date(p.loan_end), status_date), issues);
      if (ref.serial) d.loaned_in.push_back(ref);
      continue;
    }
    const ContractRef ref = post_registration(w, entry_contract(w, t, i, user, contract_date(p), status_date), issues);
    if (ref.serial) d.entries.push_back(ref);  // then AddSlot (the 40-slot table, not modelled)
  }
  // 2. Every record on loan whose slot-0 club is not the user club and whose +0x160 is: the loaned-out TeamContract (the station's, else
  // a new one: buyer the slot-0 club, seller the user club), then an entry PlayerContract whose end is NextContractWindowEnd(loan date)
  // when the contract ends before the loan does (asm 0x140F0AD51..0x140F0AD9A; PS4 0x1285A20 the same).
  for (uint32_t i = 0; i < w.players.size(); ++i) {
    const Player& p = w.players[i];
    if (!on_loan(p) || p.team0 == user || p.loan_owner != user) continue;
    const uint32_t status_date = status_date_of(record_168, i, issues);
    const uint32_t loan_date = record_date(p.loan_end);
    if (const Contract* tc = find_loan_contract(d.station, i, p.team0, user)) {
      d.loaned_out.push_back(reference(*tc));
    } else {
      const ContractRef ref = post_registration(w, loan_contract(i, p.team0, user, loan_date, status_date), issues);
      if (ref.serial) d.loaned_out.push_back(ref);
    }
    uint32_t end = contract_date(p);
    if (date_before(end, loan_date)) {
      const std::optional<uint32_t> e = next_contract_window_end(w, loan_date);
      if (!e && issues) issues->push_back("setup entries: events 5 and 8 missing (Calendar_NextContractWindowEnd); an entry end is left invalid");
      end = e.value_or(kDateInvalid);
    }
    const ContractRef ref = post_registration(w, entry_contract(w, t, i, user, end, status_date), issues);
    if (ref.serial) d.entries.push_back(ref);
  }
  d.entries_known = true;
}

}  // namespace pes::ml
