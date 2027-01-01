// The ML world's side of the transfer model (moved from ml_day.cpp, 2026-11-19, engineering audit step 8 stage 3; no change): the clubs' view for
// the model (transfer_world), the budgets written back (store_budgets), the deals applied to the world (apply_deals, club_contract_month), the loan
// returns (return_loans_with, return_due_loans) and one preseason window day (run_preseason_day). The 1 January moves are in winter_switch.cpp.
#include "ml/ml_day.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "ml/transfer_news.h"
#include "ml/user_commands.h"
#include "ml/user_training.h"
#include "transfer/squad_need.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <set>
#include <cstdint>
#include <tuple>
#include <string>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/renewal.h"
#include "ml/season_build.h"
#include "competition/knockout_draw.h"
#include "competition/reg106_pick.h"
#include "competition/worldcup_draw.h"
#include "match/match_day.h"
#include "team/condition.h"
#include "team/development.h"
#include "team/injury.h"
#include "team/rating.h"
#include "team/youth_intake.h"
#include "transfer/transfer_model.h"

namespace pes::ml {
using detail::apply_deals;
using detail::rating_of;
using detail::return_loans_with;
using detail::store_budgets;
using detail::transfer_world;
using detail::wage_rule;
using pes::competition::Xorshift128;

namespace detail {

// Club view for the transfer model: the sides that play as clubs (is_club_team: not national or special sides, not the exhibition sides, whose
// squads are club players on loan to them), ratings from the squad's player ratings.
pes::transfer::World transfer_world(const World& w, const DevelopmentTables& t) {
  pes::transfer::World tw;
  tw.use_budgets = w.cpu_club_budgets;
  tw.next_player_id = uint32_t(w.players.size());
  // The season starts in July: a date from June on belongs to the year's season (the 1 July switch and the preseason), earlier months to the previous year's.
  tw.season_year = int(w.date >> 16 & 0xFF) >= 6 ? int(w.date & 0xFFFF) : int(w.date & 0xFFFF) - 1;
  std::vector<uint8_t> rostered(w.players.size(), 0);
  // Players on loan, counted once each at the club that owns them (Club::loaned_out): held by a club, with a loan end, owned by another club.
  std::vector<int> loaned_out(w.teams.size(), 0);
  for (size_t i = 0; i < w.teams.size(); ++i) {
    if (!is_club_team(w.teams[i])) continue;
    for (uint32_t idx : w.teams[i].roster) {
      if (rostered[idx]) continue;
      rostered[idx] = 1;
      const Player& p = w.players[idx];
      const size_t owner = p.loan_owner & 0x3FFF;
      if (p.loan_end && owner < w.teams.size() && owner != i && w.teams[owner].handle == p.loan_owner && is_club_team(w.teams[owner])) ++loaned_out[owner];
    }
  }
  std::fill(rostered.begin(), rostered.end(), 0);
  // Players the game's search does not hand out because of the user club's deals (transfer::Player::search_excluded; session 132).
  std::vector<uint8_t> unsearchable(w.players.size(), 0);
  for (uint32_t p : queued_deal_players(w.deals)) if (p < unsearchable.size()) unsearchable[p] = 1;
  for (uint32_t p : offer_table_players(w.deals)) if (p < unsearchable.size()) unsearchable[p] = 1;
  for (size_t i = 0; i < w.teams.size(); ++i) {
    const Team& tm = w.teams[i];
    if (!is_club_team(tm)) continue;
    for (uint32_t idx : tm.roster) rostered[idx] = 1;
    if (tm.roster.empty() || tm.user) continue;  // the user's club buys and sells by the user's decisions
    pes::transfer::Club c;
    c.id = uint32_t(i);
    c.tier = tm.tier;
    c.budget = tm.cpu_budget;
    c.loaned_out = loaned_out[i];
    std::vector<uint8_t> r;
    for (uint32_t idx : tm.roster) {
      const int v = rating_of(w, idx, t);
      r.push_back(uint8_t(v));
      c.squad.push_back({idx, v, w.players[idx].age, int(w.players[idx].f14a & 6), w.players[idx].contract_year, int(pes::transfer::pos_group(w.dev[idx].f[0])), w.players[idx].loan_end != 0, w.players[idx].wage,
                         unsearchable[idx] != 0});
    }
    c.rating = pes::team::team_rating(r);
    tw.clubs.push_back(std::move(c));
  }
  // The free pool: records in use that no club holds, other than the youth pool (state 3), the players the game retires at the next switch
  // (flag bit 26; state 4 is what a flagged player was left as) and a loaned player's record.
  for (size_t idx = 0; idx < w.players.size(); ++idx) {
    const Player& p = w.players[idx];
    const int state = int(p.w13c & 0xF);
    if (rostered[idx] || !w.dev[idx].present || state == 3 || state == 4 || (p.w13c >> 26 & 1) || p.loan_end) continue;
    tw.pool.push_back({uint32_t(idx), rating_of(w, uint32_t(idx), t), p.age, 0, 0, int(pes::transfer::pos_group(w.dev[idx].f[0])), false, 0,
                       unsearchable[idx] != 0});
  }
  return tw;
}

// The month a contract signed at club `team` ends in: 1 (31 January) when most of its players' contracts do, else 8 (31 August). The game's calendar is the club's league's; this is the
// proxy the switch's regens already use (515 of 515 on probe 48). Dumps: of the movers of the July and August 2021 windows 147 of 487 permanent (30 percent), 75 of 238 loans and 64 of 159 free
// signings (40 percent) hold a month-1 contract; the regens placed on 1 January 2023 406 of 435, on 1 July 2022 30 of 496; club players with a month-1 contract 6,356 (June 2021), 6,319 (July 2022), 6,442 (Jan 2023).
int club_contract_month(const World& w, uint32_t team) {
  size_t winter = 0, total = 0;
  for (uint32_t o : w.teams[team].roster) {
    const Player& q = w.players[o];
    if (!q.contract_year) continue;
    ++total;
    winter += q.contract_month == 1;
  }
  return total && 2 * winter > total ? 1 : 8;
}
// The model's budgets live in the world between calls (transfer_world rebuilds the model's view each time).
void store_budgets(World& w, const pes::transfer::World& tw) {
  for (const auto& c : tw.clubs) w.teams[c.id].cpu_budget = c.budget;
}
// mark: summer-window deals set +0x13C bits 4 and 5 on the mover (probe 43: 41 of 41, 34 of 34, 51 of 51 movers; probe 47 preseason: 22 of 22, 28 of 28,
// 40 of 40, 36 of 36). The 1 January moves do not (probe 45: 27 of 509 movers).
size_t apply_deals(World& w, const DevelopmentTables& t, const std::vector<pes::transfer::Deal>& deals, bool mark) {
  for (const auto& d : deals) {
    if (d.from >= 0 || d.kind == pes::transfer::DealKind::Free)   // else a new player gets his first club
      note_transfer(w, {d.player, d.from >= 0 ? w.teams[size_t(d.from)].handle : kNoTeamSlot, w.teams[d.to].handle, int32_t(d.fee), w.date,
                        uint8_t(w.players[d.player].w13c & 0xF), d.kind == pes::transfer::DealKind::Loan});
    if (d.from >= 0) {
      roster_remove(w, w.teams[size_t(d.from)], d.player, t.rating);
    }
    roster_add(w, w.teams[d.to], d.player, t.rating);
    Player& pl = w.players[d.player];
    if (d.kind == pes::transfer::DealKind::Free) {  // a free agent signs: placed (state 0)
      pl.w13c &= ~0xFu;
      w.dev[d.player].state = 0;
    }
    // A permanent move or a free signing sets the wage by the wage rule at the new club; a loan keeps it (probe 42, 8 July to 8 August 2021: 457 of 487
    // permanent movers hold the rule's value at the new club and the other 30 held it already, 0 of 238 loanees changed; free signings 148 of 159 changed to it
    // and the rest held it; probe 51, 2 to 29 January 2023: 186 of 214 and 71 of 72 equal it, 0 of 181 loanees changed).
    if ((d.kind == pes::transfer::DealKind::Free || d.kind == pes::transfer::DealKind::Perm) && t.rating.complete())
      pl.wage = wage_rule(w, d.player, rating_of(w, d.player, t), int32_t(d.to));
    if (mark) pl.w13c |= 0x30u;
    pl.f14a &= ~6u;  // a deal ends the listing (probe 42: 24 of 24 listed movers)
    if (d.kind != pes::transfer::DealKind::Loan && d.contract_end_year) {
      pl.contract_year = d.contract_end_year;
      pl.contract_month = club_contract_month(w, d.to);  // ours (proxy): a month-8 contract for everybody let the winter population die out, and with it the winter retirements
    }
    // A loan (probe 42 and 43: +0x16C set and +0x14A bit 0 set on 565 of 565 and 428 of 428 loaned players, none on others; the owner in +0x160 is the
    // club he left, and a player loaned out again keeps his parent (FINDINGS 2026-11-07: 13 of 38); contract and wage stay, FINDINGS 2026-11-07). The end is the last day of
    // the month the model draws (probe 42 / 43 / 45: every loan end is 30 June or 31 December).
    if (d.kind == pes::transfer::DealKind::Loan && d.loan_end_yyyymm > 0) {
      const int ym = d.loan_end_yyyymm % 100;
      pl.loan_end = make_date(d.loan_end_yyyymm / 100, ym, ym == 12 ? 31 : 30);
      if (d.from >= 0 && !(pl.f14a & 1)) pl.loan_owner = w.teams[size_t(d.from)].handle;  // already on loan: the parent stays
      pl.f14a |= 1u;
    } else if (pl.loan_end) {  // bought or signed while on loan: the new club owns him (inferred; the 25 of 38 permanent moves of loaned players)
      pl.loan_end = 0;
      pl.f14a &= ~1u;
    }
    if (d.from >= 0) big_transfer_message(w, d.player, w.teams[size_t(d.from)].handle, w.teams[d.to].handle, d.kind == pes::transfer::DealKind::Loan);
  }
  return deals.size();
}

}  // namespace detail

namespace {
// Date words sort as (year, month, day).
uint32_t date_key(uint32_t d) { return (d & 0xFFFF) << 16 | (d >> 16 & 0xFF) << 8 | d >> 24; }

}  // namespace
namespace detail {
// Loan returns (ContractExpiry_HandleEvent, message 0x10C000D; probe 42: 396 of 402 loans ending 2021-06-30 are back at the parent club on 1 July, the other 6 were
// sold on; probe 45: 477 of the 478 loans ending 2021-12-31 are back at the owner on 1 January 2022): a loan whose end has come sends the player to the club in
// +0x160, which then holds the loan club, and the loan end is cleared. A loan whose player no club holds, or whose owner is no club or is the holder (bought
// out), only loses its loan end and flag. probable (read from the dumps, not from code).
size_t return_loans_with(World& w, std::vector<int32_t>& club_of, uint32_t today, const pes::team::RatingTables& rating,
                         const std::function<void(uint32_t player)>& user_leaver) {
  size_t returned = 0;
  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    Player& p = w.players[idx];
    if (!p.loan_end || date_key(p.loan_end) > date_key(today)) continue;
    // ContractExpiry_PostMove (0x140FCFAF0; A7 path L, session 118, probable): before the move, the user station's loan TeamContract for
    // the player, his holder and his owner (sub_140F592C0) whose BuyOutOption was not exercised (payload byte +0x10 0) ends its held
    // PlayerContract: status 7, unregistered by the station's next daily step. The loan TeamContract itself is not touched there (its own
    // end is not read). The station holds only the user club's contracts, so nothing changes for CPU loans.
    if (on_loan(p) && club_of[idx] >= 0)
      if (Contract* lc = find_loan_contract(w.deals.station, idx, w.teams[size_t(club_of[idx])].handle, p.loan_owner); lc && lc->buyout && lc->buyout->byte_10 == 0)
        for (Contract& h : w.deals.station.contracts)
          if (h.id == lc->buyout->held) h.status = 7;
    const size_t owner = p.loan_owner & 0x3FFF;
    const bool owner_ok = owner < w.teams.size() && w.teams[owner].handle == p.loan_owner && is_club_team(w.teams[owner]);
    if (club_of[idx] < 0 || !owner_ok || int32_t(owner) == club_of[idx]) {
      p.loan_end = 0;
      p.f14a &= ~1u;
      continue;
    }
    // A loan-in sent back leaves the manager's club: his training entry goes (MLUser_TrainingTable_Remove; probe 48: 7 of 7, probable), and his meter row.
    if (w.teams[size_t(club_of[idx])].handle == w.manager_club) user_player_gone(w, idx);
    for (Team& tm : w.teams) if (is_club_team(tm)) roster_remove(w, tm, idx, rating);  // not the national squads: they keep their 23 records when a record is moved or reset (probes 38 to 49: 2,346 entries in every dump)
    roster_add(w, w.teams[owner], idx, rating);
    const uint32_t holder = w.teams[size_t(club_of[idx])].handle;
    p.loan_owner = holder;
    p.loan_end = 0;
    p.f14a &= ~7u;  // probe 42: 395 of 402 returned players lose bits 0..2 (on loan, listed); deal movers lose their listing
    // MLTransfer_Player_Move's 0x10C0015 for a move touching the user club (move record type 2, no contract): the held loan TeamContract
    // leaves loaned_in / loaned_out (A7 I2a-0).
    user_club_move(w, {2, idx, holder, w.teams[owner].handle});
    club_of[idx] = int32_t(owner);
    if (user_leaver && holder == w.manager_club) user_leaver(idx);
    ++returned;
  }
  return returned;
}

std::function<void(uint32_t)> emergency_hook(World& w, const MlTables& t, Xorshift128& rng, std::vector<int32_t>& club_of,
                                             std::vector<std::string>& issues) {
  return [&](uint32_t leaver) {
    if (const std::optional<uint32_t> p = emergency_signing(w, t, leaver, rng, issues)) club_of[*p] = int32_t(w.players[*p].team0 & 0x3FFF);
  };
}

}  // namespace detail

size_t return_due_loans(World& w, const pes::team::RatingTables& rating) {
  std::vector<int32_t> club_of(w.players.size(), -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  return return_loans_with(w, club_of, w.date, rating);
}

void player_leaves(World& w, uint32_t player, size_t team, const pes::team::RatingTables& rating) {
  Player& p = w.players[player];
  const uint32_t from = team < w.teams.size() ? w.teams[team].handle : kNoTeamSlot;
  // MLTransfer_PostUserMove (0x140F16FA0): a player leaving the manager's club posts message 0x10C0015 with the move record (type 5); its
  // handler FUN_140F069E0 drops his squad-meter entry for any type but 1 (squad_meter.h). Delivery is deferred; nothing reads a departed
  // player's entry before it.
  if (from != kNoTeamSlot && from == w.manager_club) {
    user_player_gone(w, player);  // and the same handler's MLUser_TrainingTable_Remove (user_training.h)
  }
  // A state-3 player (the youth pool) also posts 0x10C0015 to the youth manager (0x140F17080), whose handler YouthManager_OnMoveRecord
  // (0x140FABDB0) drops his training entry and his meter row for this move type (5, no destination); the message it posts on is news text.
  if ((p.w13c & 0xF) == 3) user_player_gone(w, player);
  if (team < w.teams.size()) roster_remove(w, w.teams[team], player, rating);  // MLTransfer_Player_RemoveFromTeam
  p.loan_owner = from;
  p.f14a &= ~6u;
  p.team0 = kNoTeamSlot;
  // TransferManager_OnPlayerLeaves 0x140F153B0 (decompile, session 95): development phase +0x150 1..2 -> 0 and 18 -> 13 (both also clear
  // +0x140 bits 30-31, not modelled); then the record fields below. dword +0x158 is cleared too: no World field holds it (not modelled).
  if (w.dev[player].phase == 1 || w.dev[player].phase == 2) w.dev[player].phase = 0;
  else if (w.dev[player].phase == 18) w.dev[player].phase = 13;
  p.days_out = 0;  // byte +0x148
  p.f149 = 0;      // byte +0x149
  p.w13c = (p.w13c & 0xF9FFFFF4u) | 4u;
  w.dev[player].state = 4;
  if (w.dev[player].f[0x30] < 5)
    p.w13c = p.loan_owner == w.manager_club ? p.w13c | 0x60000000u : p.w13c & 0x9FFFFFFFu;
  else
    p.w13c = (p.w13c & 0xDFFFFFFFu) | 0x40000000u;
  p.contract_year = 0;  // +0x138 = Date_Invalid
  p.contract_month = 0;
  set_loan_flag(p, false);
  p.loan_end = 0;  // +0x16C = Date_Invalid
  // The SdComponent 0x10C0015 handler's held-contract part (A7 I2a-0), move record type 5: the entry about the player is erased and its
  // contract unregistered.
  if (from != kNoTeamSlot) user_club_move(w, {5, player, from, kNoTeamSlot});
}

void contract_expires(World& w, uint32_t player, size_t team, const pes::team::RatingTables& rating, std::string* issue) {
  Player& p = w.players[player];
  // TransferManager_OnContractExpired posts the same 0x10C0015 (move record type 4) for the manager's club: the meter entry goes.
  if (team < w.teams.size() && w.teams[team].handle == w.manager_club) {
    user_player_gone(w, player);  // and the same handler's MLUser_TrainingTable_Remove (user_training.h)
  }
  if (team < w.teams.size()) roster_remove(w, w.teams[team], player, rating);  // MLTransfer_Player_RemoveFromTeam (and the inlined phase step)
  p.w13c = (p.w13c & 0xFFFFFFF2u) | 2u;  // state 2: a free agent
  w.dev[player].state = 2;
  p.days_out = 0;  // byte +0x148
  p.contract_year = 0;  // +0x138 = Date_Invalid
  p.contract_month = 0;
  set_loan_flag(p, false);
  p.loan_end = 0;  // +0x16C = Date_Invalid
  // The same handler for move record type 4 (A7 I2a-0): the entry erased and its contract unregistered.
  if (team < w.teams.size()) user_club_move(w, {4, player, w.teams[team].handle, kNoTeamSlot});
}

void player_released(World& w, uint32_t player, size_t team, const pes::team::RatingTables& rating) {
  Player& p = w.players.at(player);
  const uint32_t from = w.teams.at(team).handle;
  user_player_gone(w, player);
  roster_remove(w, w.teams[team], player, rating);
  p.loan_owner = from;
  p.f14a &= ~6u;
  p.w13c = (p.w13c & 0xFFFFFFF2u) | 2u;
  w.dev[player].state = 2;
  p.contract_year = 0;
  p.contract_month = 0;
  user_club_move(w, {6, player, from, kNoTeamSlot});
}

namespace {
void add_issue(std::vector<std::string>& issues, const std::string& s) {
  if (std::find(issues.begin(), issues.end(), s) == issues.end()) issues.push_back(s);
}
}  // namespace

void execute_moves(World& w, const pes::team::RatingTables& rating, const std::vector<Move>& moves, std::vector<std::string>& issues) {
  std::vector<World::TransferNews> news;
  for (const Move& m : moves)
    if (!m.exchanged) news.push_back({m.player, m.from, m.to, m.fee, w.date, uint8_t(w.players[m.player].w13c & 0xF), m.loan});
  // MLTransfer_Player_RemoveFromTeam: the move record's "from" (+0x10) is the transfer offer's seller (a loaned player's owner)
  for (const Move& m : moves) {
    Player& pl = w.players[m.player];
    if (m.from != kNoTeamSlot) {
      Team* s = w.team_of(m.from);
      if (!s || !remove_and_repair(w, *s, m.player, rating))
        add_issue(issues, "a deal whose seller's squad does not hold the player (a loaned player): Team_Squad_RemovePlayer finds no entry");
    }
    pl.loan_owner = m.from;
    pl.f14a &= ~0x6u;  // +0x148 bits 17 / 18
    pl.team0 = kNoTeamSlot;
  }
  // MLTransfer_Player_AddToTeam
  for (const Move& m : moves) {
    Player& pl = w.players[m.player];
    // From no club, record +0x160 is invalid (written above), except for a state-3 player who joins the manager's club: his own new club.
    if (m.from == kNoTeamSlot && (pl.w13c & 0xF) == 3 && m.to == w.manager_club) pl.loan_owner = m.to;
    if (Team* b = w.team_of(m.to)) {
      add_and_rebuild(w, *b, m.player, rating);  // Team_Squad_AddPlayer: appended, then the lineup
      give_shirt(w, *b, m.player);
      pl.w13c &= ~0xFu;
      w.dev[m.player].state = 0;
      if (!m.loan) {
        pl.joined = w.date;  // record +0x168
        pl.wage = m.wage;
        // record +0x144 bit 30 = (the PlayerContract's offer value > 0) (asm 0x140F141C5, straight after the wage)
        if (m.offer_value) set_offer_value_flag(pl, *m.offer_value);
        else add_issue(issues, "a contract move without its offer value: record +0x144 bit 30 not written");
        pl.contract_year = date_year(m.contract_end);
        pl.contract_month = date_month(m.contract_end);
      }
      if (is_club_team(*b)) pl.team0 = b->handle;
      pl.w13c |= 0x30u;
    }
    phase_after_move(w.dev[m.player]);  // MLTransfer_PhaseAfterMove
    if (m.loan) {                       // FUN_140F178D0 (move record kind 1)
      set_loan_flag(pl, true);
      pl.loan_end = m.loan_end;
    }
    big_transfer_message(w, m.player, m.from, m.to, m.loan);
  }
  for (const auto& n : news) note_transfer(w, n);
}

void execute_buyout(World& w, const BuyoutMove& m) {
  Player& pl = w.players[m.player];
  set_loan_flag(pl, false);
  pl.loan_end = 0;  // +0x16C = Date_Invalid
  pl.wage = m.wage;
  set_offer_value_flag(pl, m.offer_value);
  pl.contract_year = date_year(m.contract_end);
  pl.contract_month = date_month(m.contract_end);
}

size_t run_preseason_day(World& w, const DevelopmentTables& t, int day_index, Xorshift128& rng) {
  auto tw = transfer_world(w, t);
  const auto deals = pes::transfer::run_preseason_day(tw, day_index, rng);
  store_budgets(w, tw);
  // The day's new listings (+0x14A bits 1 and 2) are state of the game world: without this write-back the listed players only ever got sold (the
  // dump's 26 % and 16 % ran out within two windows, which is what made the deals die out in the later seasons). A moved player's flags are cleared by apply_deals.
  for (const auto& c : tw.clubs) for (const auto& p : c.squad) if (p.listed) w.players[p.id].f14a |= uint32_t(p.listed & 6);
  return apply_deals(w, t, deals);
}

}  // namespace pes::ml
