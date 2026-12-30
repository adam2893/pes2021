// The user club's money in the Master League day (moved from ml_day.cpp, 2026-11-19, engineering audit step 8; no change): prizes and
// match bonuses (credit_user_result), the user's finished competitions (finished_user_competitions), transfer money (post_transfer_money) and the daily
// settlement (settle_user_finance). Public API in ml_day.h.
#include <algorithm>
#include <climits>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/money_view.h"
#include "ml/objectives_cycle.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "ml/standings_world.h"

namespace pes::ml {
using detail::rating_of;
}  // namespace pes::ml

namespace pes::ml {

bool owner_reward_row_pays(int key, const FinanceTables::OwnerReward& row, bool league_bits01, uint32_t target, int league_teams) {
  if (row.key != key) return false;
  if (key != 5) return true;
  // FUN_140FB62E0: byte +9 different from the league test, a target in the top half, or byte +8 set pays the row.
  return row.f2 != league_bits01 || target < uint32_t(league_teams >> 1) || row.f1;
}

void credit_user_result(World& w, const DevelopmentTables& t, int32_t prize, int32_t bonus_amount, int rating) {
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

std::vector<int> finished_user_competitions(const World& w) {
  std::vector<int> out;
  const Team* u = w.user_team();
  if (!u) return out;
  const auto entered = [&](int reg) {
    if (competition_slot(*u, reg)) return true;
    const auto it = w.reg_teams.find(reg);
    return it != w.reg_teams.end() && std::find(it->second.begin(), it->second.end(), u->handle) != it->second.end();
  };
  const auto is_final = [&](const Match& m) {
    const World::RegWords* r = reg_of(w, m.reg);
    if (!r) return false;
    if (r->type == 3 && r->w76 == -1 && m.round == 0x35 && m.rules.leg != 0) return true;
    if (r->type != 1 || r->w76 != -1) {
      const World::RegWords* parent = reg_of(w, regulation_parent_or_self(w, m.reg));
      if (!parent || parent->type != 5) return false;
    }
    return m.round == filed_rounds(w, m.reg) - 1;
  };
  for (const Match& m : w.matches) {
    if (!has_date(m.date) || date_before(m.date, w.finance.season_date) || date_before(w.date, m.date)) continue;
    if (std::find(out.begin(), out.end(), m.reg) != out.end() || !entered(m.reg)) continue;
    if (period_of(*reg_of(w, m.reg)) != 6 && is_final(m)) out.push_back(m.reg);
  }
  return out;
}

int linked_playoff(const World& w, const CompetitionTables& t, int reg, int period) {
  const auto* row = t.kickoff.find(reg);
  if (!row || !reg_of(w, reg)) return -1;
  if (period_of(*reg_of(w, reg)) == period) return reg;
  for (int id : row->links)
    if (const auto* linked = t.kickoff.find(id))
      if (const World::RegWords* r = reg_of(w, linked->id); r && period_of(*r) == period) return linked->id;
  return -1;
}

namespace {

bool goes_to_playoff(const World& w, const CompetitionTables& t, int reg, uint32_t team) {
  int playoff = linked_playoff(w, t, reg, 9);
  if (playoff == -1) playoff = linked_playoff(w, t, reg, 10);
  const auto it = w.reg_teams.find(playoff);
  return it != w.reg_teams.end() && std::find(it->second.begin(), it->second.end(), team) != it->second.end();
}

}  // namespace

void post_transfer_money(World& w, int32_t amount) {
  auto& f = w.finance;
  if (amount > 0) f.items[4] = int32_t(std::clamp<int64_t>(int64_t(f.items[4]) + amount, INT32_MIN, INT32_MAX));
  else f.expense = int32_t(std::clamp<int64_t>(int64_t(f.expense) - amount, INT32_MIN, INT32_MAX));
}

void pay_bonus_clauses(World& w, uint32_t date, std::vector<std::string>* issues) {
  const Team* user = w.user_team();
  if (!user) return;
  const auto match = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& m) {
    return m.date == date && (m.played || m.recorded) && (m.home == user->handle || m.away == user->handle);
  });
  if (match == w.matches.end()) return;
  const Match& m = *match;
  for (const Contract& c : w.deals.station.contracts) {
    if (c.kind != kContractPlayer || c.status != 5 || c.options == std::array<int32_t, 4>{}) continue;
    const uint32_t player = uint32_t(c.subject);
    if (player >= w.players.size()) continue;
    const Player& p = w.players[player];
    if (p.team0 != m.home && p.team0 != m.away) continue;
    const Match::ResultEntry* entry = nullptr;
    for (const auto& side : m.result)
      for (const auto& e : side)
        if (!entry && uint32_t(e.ref >> 32) == p.id30 && uint32_t(e.ref & 0xFFFF) == player) entry = &e;
    if (!entry) continue;
    const bool own = !on_loan(p);  // a player on loan earns the appearance bonus only
    const pes::competition::MatchGoals& g = m.goals;
    const int against = p.team0 == m.home ? g.away + g.et_away + g.pen_away : g.home + g.et_home + g.pen_home;
    bool won = false;
    if (own && c.options[kOptionWin] != 0 && entry->played && m.rules.leg != 0) {  // no win bonus for the first leg of a tie
      const std::optional<int> outcome = team_match_outcome(w, int(m.record), p.team0);
      if (!outcome && issues) issues->push_back("bonus clause: outcome of the user's match in regulation " + std::to_string(m.reg) + " not modelled; no win bonus");
      won = outcome == 0;
    }
    if (entry->played) post_transfer_money(w, -c.options[kOptionAppearance]);
    if (own && entry->goals > 0) post_transfer_money(w, -c.options[kOptionGoal]);
    if (won) post_transfer_money(w, -c.options[kOptionWin]);
    if (own && entry->played && against == 0) post_transfer_money(w, -c.options[kOptionCleanSheet]);
  }
}

namespace {
// Club_FanCount (0x14150E950) for the user club, from the squad as it stands.
uint32_t squad_fans(const World& w, const Team& club) {
  std::vector<uint32_t> fame;
  for (uint32_t idx : club.roster) fame.push_back(w.players[idx].f13c);
  return fan_counter(w.finance.has_rank, w.finance.rank_byte, std::move(fame));
}
}  // namespace

int32_t match_spectators(const World& w, const MlTables& t, const Match& m) {
  const Team *home = w.team_of(m.home), *away = w.team_of(m.away);
  if (!home || !away || t.competitions.grounds.empty()) return 0;
  const auto ground = t.competitions.grounds.find(home->stadium);
  const uint32_t seats = ground != t.competitions.grounds.end() ? ground->second : 90000;  // the game's figure for a ground it does not find
  const bool full = m.reg >= 105 && m.reg <= 107;
  return expected_spectators(team_rating_value(w, t.development, *home), seats, true, home->user ? squad_fans(w, *home) : 0, full) +
         expected_spectators(team_rating_value(w, t.development, *away), seats, false, 0, full);
}

void settle_user_finance(World& w, const MlTables& t, int event_day, int rating, bool month_settles) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  auto& f = w.finance;
  if (f.entries.empty()) f.entries.assign(300, {});
  auto rate = [&] {
    if (rating < 0) {
      std::vector<uint8_t> r;
      for (uint32_t idx : u->roster) r.push_back(uint8_t(rating_of(w, idx, t.development)));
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
    // The record the game opens for the match's regulation; none with this word set (friendlies: probe 40, 27 -> 28 June), whose gate is paid all the same.
    World::Finance::Entry* const season = rw.w230 == 0 ? &entry_for(f, m.reg) : nullptr;
    // Competition_Reg_IsPlainLeague (0x141547350) with its flag set: a league-type regulation (by its period) that is no child of another.
    const bool league = rw.w76 == -1 && is_league_type(int(rw.period()));
    const bool home = m.home == u->handle;
    const uint32_t opp = home ? m.away : m.home;
    pes::competition::VenueReg vr;  // Competition_Match_VenueNeeded: a neutral-venue match earns no gate
    vr.found = true; vr.type = rw.type; vr.kind = rw.kind; vr.parent = rw.w76;
    if (home && f.attendance > 0 && !pes::competition::venue_needed(vr, m.round, m.rules.leg)) {
      const int32_t gate = gate_base(f.attendance, league, rw.w304, rw.kind);
      if (season) season->gate += gate;
      const int outcome = [&] {
        const int c = result_code(m);
        return c == 3 ? 2 : (c == 1) == home ? 0 : 1;
      }();
      const auto ur = w.club_rank_byte.find(u->handle), orr = w.club_rank_byte.find(opp);
      const bool both = ur != w.club_rank_byte.end() && orr != w.club_rank_byte.end();
      // Team_GetRelation leaves the kind at 0 without a Derby.bin record, so only a record of kind 2 or more takes the raise away.
      const auto relation = pes::competition::get_relation(t.competitions.derbies, m.home, m.away);
      const bool raised = !relation || relation->kind <= 1;
      const int32_t share = gate_receipt(gate, outcome, both, both ? ur->second : 0, both ? orr->second : 0, raised);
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
    for (const auto& row : t.finance.bonus_table) if (row.reg == reg && row.stage == stage) { amount = row.amount; break; }
    if (amount > 0) {
      if (season) season->bonus += amount;
      const int32_t pay = match_bonus(amount, f.has_rank, f.rank_byte, rate(), f.level);
      if (pay > 0) add_item(2, pay), f.notice = {World::Finance::Notice::Kind::match_bonus, m.reg};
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
  if (event_day >= 0 && t.finance.owner_pairs.size() == 17 && t.finance.owner_rewards.size() == 12 && calendar_has_event(w, 0x20, w.date)) {
    const OwnerEvaluation season = owner_evaluation(w, t.finance);
    const int key = season.key;
    if (season.state == OwnerObjective::Achieved && key != 0) {
      const int lr = first_league_regulation(w, u->handle);  // Competition_Team_GetLeagueRegulation mode 0
      const auto* r = lr >= 0 ? reg_of(w, lr) : nullptr;
      const bool bits01 = r && r->division() == 1;
      int teams = 0;
      for (auto [id, n] : w.regs) if (id == lr) teams = n & 0x7F;
      for (const auto& row : t.finance.owner_rewards) {
        if (row.key != key) continue;
        if (!owner_reward_row_pays(key, row, bits01, season.target, teams)) continue;
        add_item(3, row.amount);
        f.notice = {World::Finance::Notice::Kind::owner_bonus, 0};
        post_message(w, amount_message(msg::kOwnerReward, row.amount));
        break;
      }
    }
  }

  // 3. The prize of every competition of the user that ended (ML_Finance_DailyUpdate 0x14133DA00's loop): each once, not when its row +0x230 is
  // set. The entry keeps the prize only when the club does not go on to a play-off; the payout is made either way.
  for (int reg : finished_user_competitions(w)) {
    const World::RegWords& rw = *reg_of(w, reg);
    if (rw.w230 != 0) continue;
    auto& en = entry_for(f, reg);
    if (en.done) continue;
    // A league's last round and a final are played on one day (all 37 root leagues of the captures), so the regulation is complete here.
    // The game would take the place of an unfinished one from its runtime record.
    if (!regulation_complete(w, reg)) continue;
    const int stage = competition_place(w, reg, u->handle);
    const auto* kr = t.competitions.kickoff.find(reg);
    const int32_t prize = kr ? prize_for_stage(kr->prizes, rw.type, rw.w304, rw.w308, stage) : 0;
    if (prize != 0 && !goes_to_playoff(w, t.competitions, reg, u->handle)) { en.prize += prize; en.stage = stage; }
    en.done = true;
    if (prize > 0) {
      const int32_t pay = prize_payout(prize, f.has_rank, f.rank_byte, rate(), f.level);
      if (pay > 0) add_item(2, pay), f.notice = {World::Finance::Notice::Kind::prize, reg};
    }
  }
  // 4. Same-day payment of items 2 and 3 (a month turn pays them with the rest in the monthly settlement).
  if (!month_settles) pay_same_day(f);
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

void recount_fans(World& w) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  w.finance.fans = squad_fans(w, *u);
}

void accrue_step_income(World& w) {
  const Team* u = w.user_team();
  if (!w.finance.loaded || !u) return;
  int64_t total = 0;
  auto& sales = w.finance.merchandise;
  std::erase_if(sales, [&](const auto& s) { return std::ranges::find(u->roster, uint32_t(s.ref & 0xFFFF)) == u->roster.end(); });   // 0x141566010, as he leaves
  for (uint32_t idx : u->roster) {
    const int32_t income = player_step_income(w.finance.fans, w.players[idx].f13c, w.finance.level);
    total += income;
    const uint64_t ref = uint64_t(w.players[idx].id30) << 32 | idx;
    auto s = std::ranges::find(sales, ref, &World::Finance::Pending::ref);
    if (s == sales.end()) s = sales.insert(sales.end(), {ref, 0});
    s->amount += income;
  }
  w.finance.fan_income = int32_t(w.finance.fans);
  const int32_t add = step_income_to_item(int32_t(total));
  w.finance.step_add = add > 0 ? add : 0;
  if (add > 0) w.finance.items[1] = int32_t(std::clamp<int64_t>(int64_t(w.finance.items[1]) + add, INT32_MIN, INT32_MAX));
}

void set_club_rank(World& w, uint8_t rank_byte, int32_t place) {
  w.finance.has_rank = true;
  w.finance.rank_byte = rank_byte;
  w.finance.rank_pos = place;
}

void add_transfer_budget(World& w, int32_t amount) {
  w.finance.transfer = int32_t(std::clamp<int64_t>(int64_t(w.finance.transfer) + finance_clamp(amount), INT32_MIN, INT32_MAX));
}

void set_last_fee(World& w, int32_t fee) { w.finance.last_fee = finance_clamp(fee); }

void add_wage_commitment(World& w, int32_t delta) {
  w.finance.wage_commit = finance_clamp(int64_t(w.finance.wage_commit) + delta);
}

int32_t severance(const World& w, uint32_t player) {
  const Player& p = w.players.at(player);
  if (p.contract_year == 0) return 0;
  const int days = days_between(contract_date(p), w.date);
  return days ? (days / 365 + 1) * (p.wage / 10) : 0;
}

void book_severance(World& w, uint32_t player) {
  const Player& p = w.players.at(player);
  auto& f = w.finance;
  const int32_t cost = -severance(w, player);
  f.severance_total += finance_clamp(cost);
  if (f.severances.size() < 10) f.severances.push_back({uint64_t(p.id30) << 32 | player, cost});
  else f.severance_rest += cost;
  add_transfer_budget(w, cost);
  f.last_severance = finance_clamp(cost);
  f.wage_commit = finance_clamp(p.wage);
}

BudgetChange take_budget_change(World& w) {
  auto& f = w.finance;
  const BudgetChange out{f.last_severance ? f.last_severance : f.last_fee, f.wage_commit};
  f.last_fee = f.last_severance = f.wage_commit = 0;
  return out;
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

void view::set_budget_choices(World& w, const std::array<view::Budget, kBudgetChoices>& choices) {
  for (size_t i = 0; i < w.finance.dest.size(); ++i) w.finance.dest[i] = int32_t(choices[i]);
  w.finance.expense_dest = int32_t(choices.back());
}

}  // namespace pes::ml
