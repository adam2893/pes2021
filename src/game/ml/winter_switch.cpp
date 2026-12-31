// The 1 January step (moved from ml_day.cpp, 2026-11-19, engineering audit step 8 stage 3; no change): the winter switch
// (run_winter_switch: loan returns, winter leavers, retirement flags, renewals, 1 January moves), the second season development
// (winter_development), the winter leavers' reset (winter_retirements) and the 2 to 31 January window (run_winter_window_day, public in ml_day.h).
#include "ml/ml_day.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/squad.h"
#include "ml/user_offer.h"
#include "transfer/squad_need.h"

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <map>
#include <set>
#include <cstdint>
#include <tuple>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/regulation_queries.h"
#include "ml/renewal.h"
#include "ml/squad_meter.h"
#include "ml/user_renewal.h"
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
#include "scout/club_pass.h"

namespace pes::ml {
using detail::apply_deals;
using detail::club_contract_month;
using detail::from_dev;
using detail::kAbilityIds;
using detail::rating_of;
using detail::return_loans_with;
using detail::set_morale;
using detail::store_budgets;
using detail::to_dev;
using detail::transfer_world;
using detail::wage_rule;
using pes::competition::Xorshift128;

// The step into 1 January (probe 45 dump 20 -> edit45_se8, 17,289 players in use; behaviour model, one capture):
//  - rule (confirmed on 566 of 566): every CPU club player flagged in +0x13C bit 26 (the winter flag rolled on 30 June, month-1
//    contracts) leaves his club with the contract cleared and the flag dropped; no regen, he stays a free record;
//  - the summer retirement flag (bit 26) is rolled on 31 December (FUN_140FD0550, run_day; read, exact on probe 40's 30 June roll);
//  - CPU contract renewals (month 8 and month 1) by years left, age band and extension, tables fitted to the same step;
//  - 16 permanent moves, 7 loans and 7 free signings (transfer model; the 477 loan returns are the first step), contracts untouched.
// shortcut: the renewal fallback and the moves' draws are not the game's; the user club is never touched; the moved players' contracts are left as they were.
namespace {
constexpr uint8_t kWinterRenewPct[2][3][4] = {{{73, 50, 62, 63}, {35, 35, 4, 0}, {0, 0, 0, 0}}, {{42, 33, 17, 89}, {84, 86, 87, 94}, {84, 91, 53, 0}}};
constexpr uint16_t kWinterRenewExt[2][3][2][5] = {
    {{{0, 200, 126, 5, 2}, {47, 53, 0, 0, 0}}, {{0, 351, 34, 28, 0}, {0, 7, 10, 4, 0}}, {{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}},
    {{{0, 22, 8, 0, 1}, {13, 4, 0, 0, 0}}, {{263, 201, 23, 16, 0}, {752, 0, 3, 3, 0}}, {{992, 242, 254, 0, 0}, {102, 115, 105, 0, 0}}}};
}  // namespace

namespace detail {
// FUN_140FD0550 (0x140FD0550, read from the disassembly 2026-11-29). In record order, every record in use without +0x13C bit 26:
//  - bl = Competition_Team_IccEligible of his team slot 0 (+0x12C), or of the user club (EditData_FindTeamByKind) when slot 0 is invalid;
//  - candidate: state nibble 0..2, age (field 0x2D) 26 or more, bl == `europe`;
//  - age 45 or more: flagged, no draw (a user-club player also gets the user's message);
//  - skipped: on the user's tracker lists (FUN_140FD0150), on loan (+0x14A bit 0), a user-club player while the year word +0x1642A1E is 0,
//    a club of 22 or fewer players, a goalkeeper (field 0 = 0) of a club with 2 or fewer unflagged goalkeepers;
//  - w = 2 * (2 * age + 20 - max(rating, 70)) with the rating at the registered position, condition 2; skipped below 1 (no draw);
//    x 5 for team id 0x10A9 unless it is the user's; a user-club player adds -30 + int(10 * Player_TeamImportance);
//  - one Below(101) at 0x140FD0D4F; flagged when w > the draw.
// shortcut: the tracker test (FUN_140FD0150, the user club's shortlists, runtime state) is taken as false, and the special ref EditData
// +0x1819540 (its own age 36 / 37 branch) as invalid, as in every dump; upgrade when a capture has either.
size_t roll_retirement_flags(World& w, const MlTables& t, bool europe, Xorshift128& rng, std::vector<std::pair<uint32_t, int>>* drawn) {
  const Team* user = manager_team(w);
  const uint32_t uh = user ? user->handle : 0xFFFFFFFFu;
  const bool bl_default = user && icc_eligible(w, t.competitions, uh);
  const auto retires = [&](uint32_t idx) {
    Player& p = w.players[idx];
    p.w13c |= 1u << 26;
    if (user && (p.team0 == uh || ((p.f14a & 1) && p.loan_owner == uh))) post_message(w, player_message(w, msg::kRetirement, idx));
  };
  size_t draws = 0;
  for (uint32_t idx = 0; idx < w.players.size() && idx < w.dev.size(); ++idx) {
    Player& p = w.players[idx];
    if (!w.dev[idx].present || (p.w13c >> 26 & 1)) continue;
    const Team* tm = p.team0 != 0xFFFFFFFFu ? w.team_of(p.team0) : nullptr;
    const bool bl = tm ? icc_eligible(w, t.competitions, p.team0) : bl_default;
    if ((p.w13c & 0xF) > 2 || p.age < 26 || bl != europe) continue;
    if (p.age >= 45) { retires(idx); continue; }
    if (p.f14a & 1) continue;
    if (tm) {
      if (tm->roster.size() <= 22) continue;
      if (w.dev[idx].f[0] == 0) {
        int gks = 0;
        for (uint32_t o : tm->roster) gks += w.dev[o].f[0] == 0 && !(w.players[o].w13c >> 26 & 1);
        if (gks <= 2) continue;
      }
    }
    int v = 2 * (2 * p.age + 20 - std::max(rating_of(w, idx, t.development), 70));
    if (v < 1) continue;
    if ((p.team0 >> 14) == 0x10A9 && p.team0 != uh) v *= 5;
    if (tm && p.team0 == uh) v += -30 - int(team_importance(w, t.development, idx, *tm, tm->tactics.positions()) * -10.0f);
    ++draws;
    if (drawn) drawn->push_back({idx, v});
    if (v > int(rng.below(101))) retires(idx);
  }
  return draws;
}
}  // namespace detail

// The CPU agents' day (MlOptions::agent_transfers): returns its deals, appends its issues.
static size_t run_agents(World& w, const MlTables& t, Xorshift128& rng, uint32_t date, std::vector<std::string>& issues,
                         std::vector<AgentPlanEntry>* plans) {
  const auto a = pes::scout::run_agents_day(w, t, rng, date);
  if (plans) plans->insert(plans->end(), a.plans.begin(), a.plans.end());
  for (const std::string& s : a.issues) if (std::find(issues.begin(), issues.end(), s) == issues.end()) issues.push_back(s);
  return a.deals.size();
}

size_t winter_retirements(World& w, const MlTables& t, Xorshift128& rng);

// Retirement_YouthPath (0x140FD1A30, decompile read 2026-11-30) in the 1 January step, with the agents (MlOptions::agent_transfers). It runs
// only while ComAgent_DailyWork's gate (+0x178947C) is set. First every state-4 record with a count in +0x13C bits 29-30 has it lowered
// by one; then every state-4 record with a count of 0 is reset and placed. The club whose Below(10) applies is +0x164 (none when invalid
// or the manager's club, EditData_FindTeamByKind(3)). Probe 51, 19 December 2022 -> 1 January 2023 (t7/scripts/winter164.py): all 418 placed
// leavers went to their +0x164 club (34 of them not the club they left), 105 stayed free, 4 went to the youth list; 8 leavers with
// count 1 stayed in state 4, and 17 state-4 records with count 1 on 19 December were placed (t7/scripts/jan1order.py).
// The count is set by the leave operation (player_leaves, C26b): 0 for f[0x30] <= 4, 2 above, 3 for the user club's loanee. A +0x164 that is
// not a club's handle frees the record without a draw (ours; the game would draw for any valid handle). Returns how many were reset.
// It runs at the end of the step (ML_DayStep_Outer: MLSeason_RunSwitchEvents after MLSeason_DevelopAll), so the new players are 16 and are not
// developed that day. Probe 114: the dump taken as the date became 1 January 2024 has every player aged and no reset; on 3 January the 502
// resets are 16.
size_t winter_youth_path(World& w, const MlTables& t, Xorshift128& rng, std::vector<std::string>* unsupported) {
  if (!(t.development.regen.complete() && t.development.season_dev.complete() && t.development.rating.complete())) return winter_retirements(w, t, rng);
  const size_t n = w.players.size();
  const Team* mt = detail::manager_team(w);
  std::vector<uint32_t> retirees;
  std::vector<int32_t> club_of(n, -1);
  for (uint32_t idx = 0; idx < n; ++idx) {
    Player& p = w.players[idx];
    if (!w.dev[idx].present || (p.w13c & 0xF) != 4) continue;
    if (p.w13c & 0x60000000u && (p.w13c -= 0x20000000u) & 0x60000000u) continue;
    retirees.push_back(idx);
    if (const Team* c = w.team_of(p.club164); c && c != mt && is_club_team(*c)) club_of[idx] = int32_t(c - w.teams.data());
  }
  auto yp = detail::youth_path(w, t, rng, retirees, club_of);
  if (unsupported) unsupported->insert(unsupported->end(), yp.unsupported.begin(), yp.unsupported.end());
  return yp.reset;
}

size_t run_winter_switch(World& w, const MlTables& t, Xorshift128& rng, int new_year, std::vector<std::string>* agent_issues) {
  const size_t n = w.players.size();
  auto is_club = [](const Team& tm) { return is_club_team(tm); };
  std::vector<int32_t> club_of(n, -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  // 0. The loans that ended on 31 December go back (return_loans_with).
  std::vector<std::string> issues;
  const auto user_leaver = detail::emergency_hook(w, t, rng, club_of, issues);
  return_loans_with(w, club_of, make_date(new_year, 1, 1), t.development.rating, user_leaver);  // the step may start before 31 December; the loans that end that day are due
  // 1. Flagged club players leave, the manager's own like the others (emulated on probe 114, session 145): Retirement_PostPlayerLeaves(0) on 31 December (event 0x11) takes only
  // records whose Competition_Team_IccEligible equals its argument (read 2026-11-29, 0x140FD10D0), so the europe-zone clubs' players
  // just flagged by the 31 December roll stay until 30 June.
  // C26b (2026-12-07): every leaver goes through the leave operation (TransferManager_OnPlayerLeaves, player_leaves: state 4, the
  // contract cleared, +0x160 the club left, the bits 29-30 countdown, days out, +0x149, the phase step), as in the summer. A flagged
  // record at no club is posted too, gated on the user club's IccEligible (Retirement_PostPlayerLeaves, as in the summer switch).
  const Team* ut = detail::manager_team(w);
  const bool user_icc = ut && icc_eligible(w, t.competitions, ut->handle);
  for (uint32_t idx = 0; idx < n; ++idx) {
    Player& p = w.players[idx];
    if (!w.dev[idx].present) continue;
    const bool gate = club_of[idx] >= 0 ? icc_eligible(w, t.competitions, w.teams[size_t(club_of[idx])].handle) : user_icc;
    // The game's branch order (0x140FD0F20, read session 135): a state-3 record of age 20 or more is posted when the gate is 0 and no
    // mode-0 queued deal holds it (Transfer_PlayerHasQueuedDeal 0x140EE9F10), the summer's state-3 counterpart (season_switch.cpp);
    // any other record by bit 26.
    if ((p.w13c & 0xF) == 3 && p.age >= 20) {
      if (gate || queued_deal_of(w.deals, idx)) continue;
    } else {
      if (!(p.w13c >> 26 & 1)) continue;
      if (gate) continue;
    }
    player_leaves(w, idx, club_of[idx] >= 0 ? size_t(club_of[idx]) : SIZE_MAX, t.development.rating);  // probe 45 dump se8 (half way through the 1 January step): 586 state-4 leavers
    club_of[idx] = -1;
    if (p.loan_owner == w.manager_club) user_leaver(idx);
  }
  if (agent_issues) agent_issues->insert(agent_issues->end(), issues.begin(), issues.end());
  // 2. The summer retirement flags are rolled on 31 December (event 0xE) by run_day before this switch (detail::roll_retirement_flags).
  // 3. Renewals of CPU clubs: the game's rule when the tables are there (renewal.h; the world still holds the ages before the ageing).
  // With the clubs' agents they are the first work of the agents' day (ComAgent_DailyWork), in run_winter_agents.
  const bool exact_renew = t.transfers.renew.loaded && t.development.rating.complete() && w.dev.size() == n;
  if (exact_renew && agent_issues) return 0;
  if (exact_renew) renew_contracts(w, t, make_date(new_year, 1, 1), false, {}, rng, nullptr, 1);
  else for (size_t k = 0; k < w.teams.size(); ++k) {
    Team& tm = w.teams[k];
    if (!is_club(tm) || tm.user) continue;
    for (uint32_t idx : tm.roster) {
      Player& p = w.players[idx];
      if (club_of[idx] != int32_t(k) || p.contract_year == 0) continue;
      const int yl = p.contract_year - new_year, mi = p.contract_month == 8 ? 0 : p.contract_month == 1 ? 1 : -1;
      if (yl < 0 || yl > 2 || mi < 0) continue;
      const int band = p.age < 23 ? 0 : p.age < 27 ? 1 : p.age < 31 ? 2 : 3, young = p.age < 27 ? 0 : 1;
      if (int(rng.below(100)) >= kWinterRenewPct[mi][yl][band]) continue;
      const auto& wt = kWinterRenewExt[mi][yl][young];
      int tot = 0;
      for (int v : wt) tot += v;
      if (!tot) continue;
      int x = int(rng.below(uint32_t(tot))), add = 1;
      for (int j = 0; j < 5; ++j) { if (x < wt[j]) { add = j + 1; break; } x -= wt[j]; }
      p.contract_year += add;
      if (p.wage > 0 && t.development.rating.complete()) p.wage = wage_rule(w, idx, rating_of(w, idx, t.development), int32_t(k), 1);  // same rule as the summer (not checked on a winter capture)
    }
  }
  // 4. Moves. With agent_issues the CPU agents move players after the ageing instead (run_winter_agents), and winter_youth_path ends the step
  // (probe 51: the step's 462 deals are 27 agent deals, then the 435 placements in record order).
  if (agent_issues) return 0;
  // The behaviour model's moves: contracts stay as they were.
  auto tw = transfer_world(w, t.development);
  if (tw.clubs.size() < 2) return 0;
  const auto deals = pes::transfer::run_winter_day(tw, rng);
  store_budgets(w, tw);
  std::vector<std::pair<uint32_t, std::pair<int, int>>> kept;
  for (const auto& d : deals) if (d.player < n && d.kind != pes::transfer::DealKind::Free) kept.push_back({d.player, {w.players[d.player].contract_year, w.players[d.player].contract_month}});
  apply_deals(w, t.development, deals, false);
  for (const auto& [idx, c] : kept) { w.players[idx].contract_year = c.first; w.players[idx].contract_month = c.second; }
  return deals.size();
}

// The CPU agents' 1 January work (ComAgent_DailyWork: the renewals, then the moves), with the ages after the ageing (probe 114, as winter_youth_path)
// and after the day's player events (order of MLMode_DailyComponentsStep; no capture logs the draws of a 1 January).
size_t run_winter_agents(World& w, const MlTables& t, Xorshift128& rng, int new_year, std::vector<std::string>& issues,
                         std::vector<AgentPlanEntry>* plans) {
  const uint32_t today = make_date(new_year, 1, 1);
  if (t.transfers.renew.loaded && t.development.rating.complete() && w.dev.size() == w.players.size()) renew_contracts(w, t, today, false, {}, rng);
  return run_agents(w, t, rng, today, issues, plans);
}

// The 1 January step develops every player a second time with the season development's rule (ML_Player_SeasonDevelop 0x1412DD510), with the
// age after the ageing. Probe 51 dump 1 (19 December 2022) to dump 2 (1 January 2023): in 16,654 of 17,222 present records outside the user club and the
// youth pool every one of the 25 abilities lies in the rule's two outcomes (x / 1000, plus 1 on a draw) with the age column of the age + 1 (14,683 with the
// age before the ageing); 523 of the 568 others are the players flagged for retirement (bit 26) at 19 December, whose abilities fall by about 5 on
// average by a rule not found (the model keeps them: they leave in the same step, state 4 here). The step's draws are not logged, so the order of
// the draws against the step's other blocks is ours (test winter_development; the mean rating change by age equals the summer step's, see
// docs/ml-audit-2026-11-16.md). Skipped as in the summer: states 3 (youth pool), 4, 5 and 6 and the user club's players.
void winter_development(World& w, const DevelopmentTables& t, Xorshift128& rng) {
  if (!t.season_dev.complete()) return;  // the fitted model is a per-year share: not applied twice
  const size_t n = w.players.size();
  std::vector<uint8_t> user(n, 0);
  for (const Team& tm : w.teams) if (tm.user && is_club_team(tm)) for (uint32_t idx : tm.roster) if (idx < n) user[idx] = 1;
  for (uint32_t idx = 0; idx < n && idx < w.dev.size(); ++idx) {
    if (!w.dev[idx].present || user[idx]) continue;
    const int state = int(w.players[idx].w13c & 0xF);
    if (state >= 3 && state <= 6) continue;
    auto d = to_dev(w, idx);
    const Player& pp = w.players[idx];
    pes::team::apply_season_development_exact(d, t.season_dev, pp.age_adj, pp.growth, w.dev[idx].f[0xD] != 0, rng);
    from_dev(w, idx, d);
  }
}

// The winter leavers retire and are reset: probe 51 (the 531 messages 0x10C0010 of 31 December 2022 are the flagged players; the dumps of 19 December and 1 January show 546 records
// reset to age 16, 8 free records in state 4 left on 1 January): 384 stay at their club (72 percent), 35 go to another club, 104 stay free (states 1 and 2); probe 45 to 46: 581 reset,
// 474 at a club (82 percent). The model does it on the next day's step (the dump of probe 45 taken half way through the 1 January step still holds the leavers in state 4, and
// ml_consistency compares the model's step with it): the previous club (+0x160, set when he left) keeps him with 72 percent, another club takes him with 7 percent (ours: of three
// random clubs the one with fewest players of his position group, then the smallest squad), the rest stay free. A summer leaver (state 4 from the 1 July switch) is always free.
// The reset keeps the registered position (probe 42, 1 July: 758 of 758; probe 45 to 46: 581 of 581; probe 51: 546 of 546 by age). Returns how many were reset.
size_t winter_retirements(World& w, const MlTables& t, Xorshift128& rng) {
  const size_t n = w.players.size();
  std::vector<uint8_t> rostered(n, 0);
  std::vector<uint32_t> clubs;
  for (size_t k = 0; k < w.teams.size(); ++k) {
    if (!is_club_team(w.teams[k])) continue;
    for (uint32_t idx : w.teams[k].roster) rostered[idx] = 1;
    if (!w.teams[k].user) clubs.push_back(uint32_t(k));
  }
  size_t reset = 0;
  for (uint32_t idx = 0; idx < n; ++idx) {
    Player& p = w.players[idx];
    if (!w.dev[idx].present || rostered[idx] || (p.w13c & 0xF) != 4) continue;
    // The reset keeps the record's registered position (probe 42, 1 July: 758 of 758; probe 45 to 46: 581 of 581), as the switch's regen_reset does; the exact reset when
    // the tables are there, else the fitted regen with the position put back.
    const int regpos = w.dev[idx].f[0];
    uint32_t prev_club = 0xFFFFFFFFu;  // his club when he left (+0x160), if it is a club that plays
    if (const Team* pc = w.team_of(p.loan_owner); pc && is_club_team(*pc) && !pc->user && p.loan_end == 0) prev_club = uint32_t(pc - w.teams.data());
    if (t.development.regen.complete() && t.development.season_dev.complete() && t.development.rating.complete()) {
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      p.growth = pes::team::regen_reset(g, p.age, p.growth, t.development.season_dev, t.development.rating, t.development.regen, w.dev[idx].f[0x30], rng);
      p.age_adj = int(int32_t(p.growth << 4) >> 28);
      for (int id : kAbilityIds) w.dev[idx].f[size_t(id)] = g[size_t(id)];
    } else {
      from_dev(w, idx, pes::team::make_regen(rng));
      w.dev[idx].f[0] = regpos;
    }
    detail::set_age(w, idx, 16);
    p.cond = 2; p.stamina = 100; p.days_out = 0; p.f13c = 0; p.f14a = 0; p.loan_end = 0; p.loan_owner = 0xFFFFFFFFu;
    p.w13c &= ~((1u << 26) | 0x30u | 0xFFFu << 6 | 0xFu);
    set_morale(p, 40);
    w.dev[idx].phase = 0; w.dev[idx].progress = 0; w.dev[idx].bucket = 0;
    p.contract_year = 0; p.contract_month = 0;
    uint32_t to = 0xFFFFFFFFu;
    const uint32_t draw = rng.below(1000);
    if (prev_club != 0xFFFFFFFFu && draw < 723) {
      to = prev_club;
    } else if (!clubs.empty() && prev_club != 0xFFFFFFFFu && draw < 723 + 66) {
      const int grp = int(pes::transfer::pos_group(regpos));
      auto have = [&](uint32_t c) { size_t k = 0; for (uint32_t o : w.teams[c].roster) k += int(pes::transfer::pos_group(w.dev[o].f[0])) == grp; return k; };
      to = clubs[rng.below(uint32_t(clubs.size()))];
      for (int k = 0; k < 2; ++k) {
        const uint32_t c = clubs[rng.below(uint32_t(clubs.size()))];
        if (have(c) < have(to) || (have(c) == have(to) && w.teams[c].roster.size() < w.teams[to].roster.size())) to = c;
      }
    }
    if (to != 0xFFFFFFFFu) {
      // The game places a kept regen through Retirement_SignKeptRegens, whose offer ComAgent_Offer_SquadBlocked refuses when the club cannot take
      // one more (sign_kept_regen, as the summer switch and winter_youth_path). Without this check a full club's add was skipped by
      // Team_Squad_AddPlayer while slot 0 was still written (session 102: idle audit, club 1218 at 40, 2 January 2023). A refused record stays
      // without a club in state 0 with no contract; the contract draw is still taken (the youth path's offer draws before its check), so the
      // draws are those of a placed record. +0x164 is set only on signing (sign_kept_regen). approximate: the game's youth path frees a
      // refused record with a Below(2) state draw (detail::youth_path, T7 A1-2); this agents-off model does not.
      const bool signed_on = sign_kept_regen(w, w.teams[to], idx, t.development.rating, offer_value(w, t, idx, w.teams[to].handle));
      const int years = 1 + int(rng.below(3));
      if (signed_on) {
        p.contract_year = w.year + years;
        p.contract_month = club_contract_month(w, to);  // probe 51: 406 of the 435 regens placed on 1 January 2023 have a month-1 contract
      } else {
        to = 0xFFFFFFFFu;
      }
    } else {
      p.w13c |= rng.below(261) < 147 ? 1u : 2u;  // free regen states 1 and 2 (147 / 114)
    }
    w.dev[idx].state = int(p.w13c & 0xF);
    if (t.development.rating.complete()) {
      const int rating = rating_of(w, idx, t.development);
      p.f13c = signing_f13c(rating, w.dev[idx].f[0x30]);
      p.w13c = (p.w13c & ~(0xFFFu << 6)) | p.f13c << 6;
      p.wage = wage_rule(w, idx, rating, to == 0xFFFFFFFFu ? -1 : int32_t(to));
    }
    ++reset;
  }
  return reset;
}

size_t run_winter_window_day(World& w, const MlTables& t, int january_day, Xorshift128& rng, std::vector<std::string>* agent_issues,
                             std::vector<AgentPlanEntry>* agent_plans) {
  if (january_day == 2 && !agent_issues) winter_retirements(w, t, rng);  // with the agents the 1 January step resets them (winter_youth_path)
  if (agent_issues) return run_agents(w, t, rng, make_date(int(w.date & 0xFFFF), 1, january_day), *agent_issues, agent_plans);
  // "1st window transfers" Disabled: as in the summer (ml::run_until), only the club pass of a day the game stops on.
  const uint32_t date = make_date(int(w.date & 0xFFFF), 1, january_day);
  if (!first_window_open(w, date).value_or(true)) return date == w.date ? pes::scout::run_creation_club_pass(w, t, rng).deals.size() : 0;
  auto tw = transfer_world(w, t.development);
  if (tw.clubs.size() < 2) return 0;
  const auto deals = pes::transfer::run_winter_window_day(tw, january_day, rng);
  store_budgets(w, tw);
  std::vector<std::pair<uint32_t, std::pair<int, int>>> kept;  // as the 1 January moves: contracts stay as they were
  for (const auto& d : deals) if (d.kind != pes::transfer::DealKind::Free) kept.push_back({d.player, {w.players[d.player].contract_year, w.players[d.player].contract_month}});
  apply_deals(w, t.development, deals, false);
  for (const auto& [idx, c] : kept) { w.players[idx].contract_year = c.first; w.players[idx].contract_month = c.second; }
  return deals.size();
}

}  // namespace pes::ml
