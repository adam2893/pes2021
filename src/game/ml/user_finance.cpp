// The user club's money in the Master League day (moved from ml_day.cpp, 2026-11-19, engineering audit step 8; no change): prizes and
// match bonuses (credit_user_result), the user's stage in a regulation (user_stage), transfer money (post_transfer_money) and the daily
// settlement (settle_user_finance). Public API in ml_day.h.
#include <algorithm>
#include <climits>
#include <cstdint>
#include <set>
#include <vector>

#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/objectives_cycle.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
using detail::rating_of;
}  // namespace pes::ml

namespace pes::ml {

bool owner_reward_row_pays(int key, const MlTables::OwnerReward& row, bool league_bits01, uint32_t target, int league_teams) {
  if (row.key != key) return false;
  if (key != 5) return true;
  // FUN_140FB62E0: byte +9 different from the league test, a target in the top half, or byte +8 set pays the row.
  return row.f2 != league_bits01 || target < uint32_t(league_teams >> 1) || row.f1;
}

void credit_user_result(World& w, const MlTables& t, int32_t prize, int32_t bonus_amount, int rating) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  auto& f = w.finance;
  if (rating < 0) {
    std::vector<uint8_t> r;
    for (uint32_t idx : u->roster) r.push_back(uint8_t(rating_of(w, idx, t)));
    rating = pes::team::team_rating(r);
  }
  int64_t add = 0;
  if (prize > 0) add += std::max(0, prize_payout(prize, f.has_rank, f.rank_byte, rating, f.level));
  if (bonus_amount > 0) add += std::max(0, match_bonus(bonus_amount, f.has_rank, f.rank_byte, rating, f.level));
  if (add <= 0) return;
  f.items[2] = int32_t(std::clamp<int64_t>(int64_t(f.items[2]) + add, INT32_MIN, INT32_MAX));
  // Same-day payment of items scheduled 0 (2 and 3): 0x14133C4F0.
  for (size_t i : {size_t(2), size_t(3)}) {
    if (!f.items[i]) continue;
    int32_t& b = f.dest[i] == 0 ? f.transfer : f.wage;
    b = int32_t(std::clamp<int64_t>(int64_t(b) + finance_clamp(f.items[i]), INT32_MIN, INT32_MAX));
    f.items[i] = 0;
  }
}

}  // namespace pes::ml

namespace pes::ml {
namespace {

World::Finance::Entry& entry_for(World::Finance& f, int reg) {
  if (f.entries.empty()) f.entries.assign(300, {});
  for (auto& e : f.entries) if (e.reg == reg) return e;
  for (auto& e : f.entries) if (e.reg == -1) { e.reg = reg; return e; }
  return f.entries.back();
}

void pay_same_day(World::Finance& f) {
  for (size_t i : {size_t(2), size_t(3)}) {
    if (!f.items[i]) continue;
    int32_t& b = f.dest[i] == 0 ? f.transfer : f.wage;
    b = int32_t(std::clamp<int64_t>(int64_t(b) + finance_clamp(f.items[i]), INT32_MIN, INT32_MAX));
    f.items[i] = 0;
  }
}

// Winner code of FUN_1414E19B0 from the goal bytes: 1 home, 2 away, 3 draw (penalties decide when either side has some).
int result_code(const Match& m) {
  const auto& g = m.goals;
  const int h = g.home + g.et_home + g.pen_home, a = g.away + g.et_away + g.pen_away;
  const bool pens = g.pen_home != 0 || g.pen_away != 0;
  const int ph = pens ? g.pen_home : h, pa = pens ? g.pen_away : a;
  return ph > pa ? 1 : ph < pa ? 2 : 3;
}

}  // namespace

int user_stage(const World& w, const MlTables& t, int reg) {
  (void)t;
  const Team* u = w.user_team();
  const auto rw_it = w.reg_words.find(reg);
  if (!u || rw_it == w.reg_words.end()) return -1;
  const auto& rw = rw_it->second;
  std::vector<const Match*> recs;
  bool mine = false;
  for (const Match& m : w.matches) {
    if (m.reg != reg) continue;
    if (!(m.played || m.recorded)) return -1;  // not finished (FUN_141546C70)
    recs.push_back(&m);
    mine = mine || m.home == u->handle || m.away == u->handle;
  }
  if (recs.empty() || !mine) return -1;
  if (rw.type == 1) {
    const auto table = reg_table(w, reg);
    for (size_t i = 0; i < table.size(); ++i)
      if (table[i].team == u->handle) return i + 1 < 0x1D ? int(i) + 1 + 12 : 0x2B;
    return -1;
  }
  if (rw.type != 3) return -1;
  // Knockout: the final is the record with round code 0x35 (the highest record otherwise); the third place match is 0x36.
  const Match* fin = nullptr;
  const Match* third = nullptr;
  int first_round = 0x7FFF;
  for (const Match* m : recs) {
    if (m->round == 0x35 || (!fin && m == recs.back())) fin = m;
    if (m->round == 0x36) third = m;
    first_round = std::min(first_round, m->round);
  }
  auto winner_of = [](const Match* m) { const int c = result_code(*m); return c == 1 ? m->home : m->away; };
  auto loser_of = [](const Match* m) { const int c = result_code(*m); return c == 1 ? m->away : m->home; };
  const uint32_t period = rw.w308 >> 23 & 0x3F;
  if (period == 4 || period == 0x17) return winner_of(fin) == u->handle ? 0 : 0xC;
  if (winner_of(fin) == u->handle) return 0;
  if (loser_of(fin) == u->handle) return 1;
  if ((rw.w304 >> 9 & 1) && third) {
    if (winner_of(third) == u->handle) return 2;
    if (loser_of(third) == u->handle) return 3;
  }
  // FUN_141543B90 (read, taken as the regulation's first round code): the stage of a club that went out earlier.
  switch (first_round) {
    case 0x2E: return 8;
    case 0x2F: return (rw.w308 & 0x7F0000) > 0x200000 ? 0x29 : 6;
    case 0x30: return 6;
    case 0x33: return 5;
    case 0x34: case 0x36: return 4;
    default: return 0x2A;
  }
}

void post_transfer_money(World& w, int32_t amount) {
  auto& f = w.finance;
  if (amount > 0) f.items[4] = int32_t(std::clamp<int64_t>(int64_t(f.items[4]) + amount, INT32_MIN, INT32_MAX));
  else f.expense = int32_t(std::clamp<int64_t>(int64_t(f.expense) - amount, INT32_MIN, INT32_MAX));
}

void settle_user_finance(World& w, const MlTables& t, int event_day, int rating) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  auto& f = w.finance;
  if (f.entries.empty()) f.entries.assign(300, {});
  auto rate = [&] {
    if (rating < 0) {
      std::vector<uint8_t> r;
      for (uint32_t idx : u->roster) r.push_back(uint8_t(rating_of(w, idx, t)));
      rating = pes::team::team_rating(r);
    }
    return rating;
  };
  auto add_item = [&](size_t i, int64_t v) { f.items[i] = int32_t(std::clamp<int64_t>(int64_t(f.items[i]) + v, INT32_MIN, INT32_MAX)); };

  // 1. Finance_UserGateReceipts (0x14133DFC0) for each finished user match not yet booked.
  for (Match& m : w.matches) {
    if (m.fin_done || !(m.played || m.recorded) || !(m.home == u->handle || m.away == u->handle)) continue;
    m.fin_done = true;
    const auto rw_it = w.reg_words.find(m.reg);
    if (rw_it == w.reg_words.end()) continue;
    const auto& rw = rw_it->second;
    entry_for(f, m.reg);  // the record the game opens for the match's regulation
    // FUN_141547350(reg, 1): a child regulation is never league-type; otherwise FUN_1414CF750 (taken as regulation type 1).
    const bool league = rw.w76 == -1 && rw.type == 1;
    const bool home = m.home == u->handle;
    const uint32_t opp = home ? m.away : m.home;
    pes::competition::VenueReg vr;  // Competition_Match_VenueNeeded: a neutral-venue match earns no gate
    vr.found = true; vr.type = rw.type; vr.kind = rw.kind; vr.parent = rw.w76;
    if (home && f.attendance > 0 && !pes::competition::venue_needed(vr, m.round, m.rules.leg)) {
      const int32_t gate = gate_base(f.attendance, league, rw.kind);
      const int outcome = [&] {
        const int c = result_code(m);
        return c == 3 ? 2 : (c == 1) == home ? 0 : 1;
      }();
      const auto ur = w.club_rank_byte.find(u->handle), orr = w.club_rank_byte.find(opp);
      const bool both = ur != w.club_rank_byte.end() && orr != w.club_rank_byte.end();
      const bool derby = pes::competition::rival_eligible(t.rivals, u->handle, opp);
      const int32_t share = gate_receipt(gate, outcome, both, both ? ur->second : 0, both ? orr->second : 0, derby);
      if (share > 0) add_item(0, share);
    }
    // Finance_MatchBonusAmount (0x141567540): no bonus in league-type regulations; the table row {resolved reg, stage} gives
    // the amount. Not ported: the knockout-round fallback for rows with amount 0 or missing (0x2E 200, 0x2F 500, 0x33 1000,
    // 0x34 2000, 0x35 3000): the game paid no bonus for regs 7, 86 and 108 finals, so an exclusion test (FUN_1414CFB20 /
    // CFDA0 / 141548120 / 141510F00, unread) must apply to them first.
    if (league) continue;
    const int reg = rw.w76 != -1 ? rw.w76 : m.reg;
    if (reg == 1) continue;
    const int stage = m.round < 0x2E ? 0x37 : m.round;
    int amount = 0;
    for (const auto& row : t.bonus_table) if (row.reg == reg && row.stage == stage) { amount = row.amount; break; }
    if (amount > 0) {
      const int32_t pay = match_bonus(amount, f.has_rank, f.rank_byte, rate(), f.level);
      if (pay > 0) add_item(2, pay);
    }
  }

  // 2. ML_Finance_DailyGameMode9 (0x14133D270): on a calendar event 0x20 day the owner reward goes to item 3 when every
  // active objective is achieved. Objectives are records 0x37..0x58 with state 1, 2 or 3 and a clear flag byte; the reward
  // key comes from the first two ids (FUN_140FB6C00), the amount from the 12-row table (FUN_140FB62E0). probe 40 26 -> 27
  // June: ids 55 and 87 (state 2) -> key 1 -> 150,000. The ids are the tier's list (OwnerObjective_TierList_Fill 0x140EC2F00) in
  // its order, active ones only (B6 F5; the fill's predicate is taken as the state test above, probable). Key 5 rows (FUN_140FB62E0,
  // read 2026-12-03): a row is skipped only when its byte +9 equals "the user league's +0x304 top bits are 01", the target position
  // (bits 6..11 of +0x20 of the first record named by the key's pair row, FUN_140FB6230 via FUN_140FB6070) is at least half the
  // league's team count (FUN_140ED65F0: row +0x30A & 0x7F) and byte +8 is clear; the next key-5 row is then tried.
  if (event_day >= 0 && size_t(event_day) < w.events.size() && t.owner_pairs.size() == 17 && t.owner_rewards.size() == 12 &&
      std::count(w.events[size_t(event_day)].begin(), w.events[size_t(event_day)].end(), uint16_t(0x20))) {
    std::vector<int> ids, states;
    for (int id : objective_tier_list(w))
      if (const auto& r = w.objectives[size_t(id)]; id >= 0x37 && id <= 0x58 && r.flag == 0 && r.state >= 1 && r.state <= 3) {
        ids.push_back(id);
        states.push_back(r.state);
      }
    int agg = 0;
    if (states.size() == 1) agg = states[0];
    else if (states.size() > 1) {
      agg = std::count(states.begin(), states.end(), 2) == long(states.size()) ? 2 : std::count(states.begin(), states.end(), 1) ? 1 : 3;
    }
    int key = 0;
    if (!ids.empty()) {
      const int a = ids[0], b = ids.size() > 1 ? ids[1] : 0;
      for (const auto& row : t.owner_pairs) {
        const bool hit = b == 0 ? row.id1 == a : (row.id1 == a || row.id2 == a) && (row.id1 == b || row.id2 == b);
        if (hit) key = row.key;
      }
    }
    if (agg == 2 && key != 0) {
      const int lr = first_league_regulation(w, u->handle);  // Competition_Team_GetLeagueRegulation mode 0
      const auto* r = lr >= 0 ? reg_of(w, lr) : nullptr;
      const bool bits01 = r && (r->w304 & 0xC0000000u) == 0x40000000u;
      int teams = 0;
      for (auto [id, n] : w.regs) if (id == lr) teams = n & 0x7F;
      uint32_t target = 0xFFFFFFFFu;  // FUN_140FB6230: only keys 4 and 5 have one
      if (key == 4 || key == 5)
        for (const auto& pr : t.owner_pairs)
          if (const int first = pr.id1 != 0 ? pr.id1 : pr.id2; pr.key == key && first > 0) {  // FUN_140FB6070's first record
            if (first < int(w.objectives.size())) target = w.objectives[size_t(first)].news >> 6 & 0x3F;
            break;
          }
      for (const auto& row : t.owner_rewards) {
        if (row.key != key) continue;
        if (!owner_reward_row_pays(key, row, bits01, target, teams)) continue;
        add_item(3, row.amount);
        break;
      }
    }
  }

  // 3. The prize of every decided competition the user is in (ML_Finance_DailyUpdate's loop over FUN_141522010's list).
  // ML_Finance_DailyUpdate (0x14133DA00) skips a regulation whose row +0x230 is not 0 (B6 F6, read). shortcut: a regulation counts
  // when all its records have results and the user played in it. The game's list (Competition_UserClub_ListCompetitions 0x141522010,
  // read 2026-12-03): the user's regulations (team slots or the regulation's list) with a final record dated from the season date
  // (+0x16F0724) to today: a played round-0x35 record of a root cup (type 3), the last round ((+0x300 >> 19 & 0x3F) - 1) of a root
  // league (type 1) or of a type-5 child. Not ported: the round-code mapping to Match::round is not checked against a capture.
  std::set<int> regs;
  for (const Match& m : w.matches)
    if (m.home == u->handle || m.away == u->handle) regs.insert(m.reg);
  for (int reg : regs) {
    if (const auto* rw = reg_of(w, reg); rw && rw->w230 != 0) continue;
    auto& en = entry_for(f, reg);
    if (en.done) continue;
    const int stage = user_stage(w, t, reg);
    if (stage < 0) continue;
    const auto& rw = w.reg_words.at(reg);
    const auto* kr = t.kickoff.find(reg);
    const int32_t prize = kr ? prize_for_stage(kr->prizes, rw.type, rw.w304, rw.w308, stage) : 0;
    if (prize != 0) { en.prize += prize; en.stage = stage; }
    en.done = true;
    if (prize > 0) {
      const int32_t pay = prize_payout(prize, f.has_rank, f.rank_byte, rate(), f.level);
      if (pay > 0) add_item(2, pay);
    }
  }
  // 4. Same-day payment of items 2 and 3 (a month turn pays them with the rest in the monthly settlement).
  pay_same_day(f);
}

namespace {
constexpr size_t kPendingSlots = 34;
constexpr size_t kLedgerSlots = 100;
// The game's ref scans: a zero high dword (player id) is a free entry.
bool free_ref(uint64_t ref) { return (ref >> 32) == 0; }
}  // namespace

bool pending_signing_add(World& w, uint64_t ref, int32_t wage) {
  auto& p = w.finance.pending;
  for (auto& e : p)
    if (free_ref(e.ref)) { e = {ref, wage}; return true; }
  if (p.size() >= kPendingSlots) return false;
  p.push_back({ref, wage});
  return true;
}

void add_transfer_budget(World& w, int32_t amount) {
  w.finance.transfer = int32_t(std::clamp<int64_t>(int64_t(w.finance.transfer) + finance_clamp(amount), INT32_MIN, INT32_MAX));
}

void set_last_fee(World& w, int32_t fee) { w.finance.last_fee = finance_clamp(fee); }

void add_wage_commitment(World& w, int32_t delta) {
  w.finance.wage_commit = finance_clamp(int64_t(w.finance.wage_commit) + delta);
}

bool ledger_append(World& w, uint64_t ref, uint32_t seller, uint32_t buyer, int32_t fee, int32_t kind, bool exchange) {
  const uint32_t user = w.manager_club;  // EditData_FindTeamByKind(3)
  if (buyer != user && seller != user) return false;
  const int32_t amount = buyer == user ? int32_t(0u - uint32_t(fee)) : fee;  // the game's 32-bit multiply by -1
  const int32_t k = exchange ? 8 : kind == 2 ? 2 : seller == user ? 5 : kind;
  auto& l = w.finance.ledger;
  for (auto& e : l)
    if (free_ref(e.ref)) { e = {ref, amount, k}; return true; }
  if (l.size() >= kLedgerSlots) return false;
  l.push_back({ref, amount, k});
  return true;
}

}  // namespace pes::ml
