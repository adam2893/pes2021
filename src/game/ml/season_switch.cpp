// The 1 July season switch (moved from ml_day.cpp, 2026-11-19, engineering audit step 8 stage 3; no change): the part before the build
// (run_season_switch_pre: loan returns, renewals, switch-day deals), the part after it (run_season_switch_post: retirement, development,
// leavers, winter flags, fallback renewals, regens, finance), both together (run_season_switch), and the wage rule. Public API in ml_day.h.
#include "ml/ml_day.h"
#include "ml/awards.h"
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
#include <stdexcept>
#include <utility>

#include "competition/continental_draw.h"
#include "competition/group_draw.h"
#include "ml/continental_next.h"
#include "ml/career_values.h"
#include "ml/contract_offer.h"
#include "ml/user_training.h"
#include "ml/regulation_queries.h"
#include "ml/renewal.h"
#include "ml/season_build.h"
#include "scout/club_plan.h"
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
using detail::from_dev;
using detail::kAbilityIds;
using detail::rating_of;
using detail::return_loans_with;
using detail::set_morale;
using detail::store_budgets;
using detail::to_dev;
using detail::transfer_world;
using detail::wage_rule;
namespace {

using pes::competition::Xorshift128;

// Renewal share (percent) of a CPU club player by contract month (summer, winter), years left (0..2), transfer-listed
// (+0x14A bit 1) and age band (<23, 23-26, 27-30, 31+), and the extension weights for +1..+5 years by months, years left
// and age (<27, 27+). Probes 42 and 47 pooled (30 June -> 1 July 2021 and 2022), CPU club players who stayed (ml_consistency PES_DEVFIT=1 prints the counts).
constexpr uint8_t kRenewPct[2][3][2][4] = {
    {{{45, 17, 80, 100}, {25, 25, 46, 69}}, {{91, 95, 96, 97}, {73, 84, 73, 79}}, {{68, 93, 66, 0}, {47, 67, 51, 0}}},
    {{{0, 0, 0, 0}, {0, 0, 0, 0}}, {{91, 50, 36, 37}, {44, 38, 22, 19}}, {{46, 46, 2, 0}, {28, 28, 14, 0}}}};
constexpr uint16_t kRenewExt[2][3][2][5] = {
    {{{0, 75, 14, 0, 1}, {43, 33, 1, 0, 0}}, {{895, 381, 37, 31, 0}, {2093, 13, 7, 14, 0}}, {{1783, 471, 415, 0, 0}, {319, 323, 349, 0, 0}}},
    {{{0, 0, 0, 0, 0}, {0, 0, 0, 0, 0}}, {{0, 142, 99, 0, 1}, {0, 34, 2, 2, 1}}, {{0, 431, 35, 31, 0}, {0, 12, 13, 7, 0}}}};

}  // namespace

namespace detail {
int32_t wage_rule(const World& w, uint32_t idx, int rating, int32_t team, int age_step) {
  const Player& p = w.players[idx];
  WageInput in;
  in.rating = rating;
  in.f13c = p.f13c;
  in.f30 = w.dev[idx].f[0x30];
  in.f149 = p.f149;
  if (w.dev[idx].state != 6) in.star_terms = star_terms(w, idx);
  if (team >= 0) {
    in.team_valid = true;
    const auto it = w.club_rank_byte.find(w.teams[size_t(team)].handle);
    in.rank_byte = it != w.club_rank_byte.end() ? it->second : 0;
    in.tier = w.teams[size_t(team)].tier;
  }
  return finance_player_wage({int32_t(p.stored_wage), p.age + age_step, p.stored_age, p.stored_rating}, in);
}

}  // namespace detail

namespace {
// What the 1 July step does to the user's money after the squad has changed (FINDINGS 2026-11-13): the popularity counter, the item-1
// accrual and the month's settlement are redone with the squad the switch leaves (the game books them after the switch: probe 42 and
// 48, the squad income equals the transfer budget's rise exactly), the season figures are reset (Finance_AccrueStepIncome's inline
// block, two Below(21) draws), the per-competition records and the owner objectives are cleared.
void switch_finance(World& w, const MlTables& t, const std::array<int, 2>* draws, Xorshift128 rng, bool keep_objectives) {
  auto& f = w.finance;
  const Team* u = w.user_team();
  if (!f.loaded || !u) return;
  std::vector<uint32_t> fs;
  for (uint32_t idx : u->roster) fs.push_back(w.players[idx].f13c);
  // The step's accrual uses the counter of the step before with the new squad's factors (probe 48: 169 = 179 x 216,549 / 228,736).
  const uint32_t fans_before = f.fans;
  f.fans = fan_counter(f.has_rank, f.rank_byte, std::move(fs));
  int64_t total = 0;
  for (uint32_t idx : u->roster) total += player_step_income(fans_before, w.players[idx].f13c, f.level);
  const int32_t add = std::max<int32_t>(step_income_to_item(int32_t(total)), 0);
  f.items[1] = int32_t(std::clamp<int64_t>(int64_t(f.items[1]) - f.step_add + add, INT32_MIN, INT32_MAX));
  f.step_add = add;
  if (f.month_settled && t.finance.complete()) {
    int64_t sum = 0, wages = 0;
    for (uint32_t idx : u->roster) {
      sum += player_monthly_income(t.finance, w.dev[idx].phase, w.dev[idx].bucket, w.players[idx].f13c, w.players[idx].wage);
      wages += w.players[idx].wage;
    }
    const int64_t delta = finance_clamp(sum) - finance_clamp(f.month_income);
    int32_t& b = f.dest[5] == 0 ? f.transfer : f.wage;
    b = int32_t(std::clamp<int64_t>(int64_t(b) + delta, INT32_MIN, INT32_MAX));
    f.transfer_snapshot = int32_t(std::clamp<int64_t>(int64_t(f.transfer_snapshot) + delta, INT32_MIN, INT32_MAX));
    f.headroom = wage_headroom(w);
    f.month_income = sum;
    f.month_wages = wages;
  }
  const int d1 = draws ? (*draws)[0] : int(rng.below(21));
  const int d2 = draws ? (*draws)[1] : int(rng.below(21));
  f.season_a = season_vary(season_a(f.rank_pos), d1);
  f.season_b = season_vary(season_b(f.fans, f.rank_pos), d2);
  f.season_date = w.date;
  f.entries.assign(300, {});
  // Pending signings are empty after the 1 July step (probe 42: 4 entries on 30 June 2021, the user club's 1 July moves in and out; none
  // on 1 July). They are freed after the settlement: the game's stored 1 July headroom is the one computed with them still listed
  // (ml_consistency switch_finance, probes 42 / 47 / 48). Whether the game removes each entry with its move or clears the table is not
  // read: the whole table is freed here.
  for (auto& p : f.pending) p = World::Finance::Pending{};
  // The transfer ledger is empty after the 1 July step (probe 42, one run: 9 entries on 30 June 2021, none on 1 July; the 1 January
  // dumps keep theirs). The clearing code is not identified (the immediate sites are the appender, two UI readers and the block's
  // constructor and creation clear), so the timing inside the step is a behavioural placement.
  f.ledger.clear();
  // shortcut: every objective state cleared (bare test options only, a career sets objective_cycle); the game runs Event19 (finished records reset) and the owner meeting instead. With
  // MlOptions::objective_cycle (keep_objectives) the cycle's Event19 does it and the records are kept here (B7a step 6, moves C7).
  if (!keep_objectives)
    for (auto& r : w.objectives) r.state = OwnerObjective::Idle;
}

// The flagged-retirement mode of a switch: whether the world holds retirement flags at all (synthetic worlds do not) and whether the
// 30 June winter roll has run (its month-1 club players keep their flag for February). Shared by the departures and the decision.
struct FlagMode { bool flags = false, after_30_june = false; };
// dep_month (agent_transfers, after the departures): per record, -1 or the contract month of a departed record, which player_leaves freed
// (bit 26 and the contract cleared); a departed record counts as flagged with that month.
FlagMode flag_mode(const World& w, const std::vector<int32_t>& club_of, const std::vector<int8_t>& dep_month = {}) {
  FlagMode m;
  size_t winter_flags = 0;
  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    const Player& p = w.players[idx];
    const bool dep = idx < dep_month.size() && dep_month[idx] >= 0;
    const bool flagged = dep || (p.w13c >> 26 & 1);
    m.flags = m.flags || (w.dev[idx].present && flagged);
    winter_flags += w.dev[idx].present && club_of[idx] >= 0 && (dep ? dep_month[idx] : p.contract_month) == 1 && flagged;
  }
  m.after_30_june = winter_flags >= 100;  // probe 42: 1 before the 30 June roll, 562 after it
  return m;
}

}  // namespace

// The part of the switch before the build (correction C2, 2026-11-19): the probe 48 draw log has the renewals at draw 636, the CPU agents'
// transfers up to 148,662 and the build from 148,665; the development (161,406) and the retiree reset come after it. The build's cup sort
// reproduces 14 of 14 game lists only with the squads after the step's moves (13 of 14 with the loan returns alone, 10 of 14 with the squads
// before the switch) and the ratings before the development (2 of 14 after it). confirmed (draw log and cup lists).
SwitchReport run_season_switch_pre(World& w, const MlTables& t, Xorshift128& rng, bool agent_transfers) {
  SwitchReport rep;
  rep.coach_market = coach_market_clubs(w);
  const size_t n = w.players.size();
  std::vector<int32_t> club_of(n, -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club_team(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  rep.on_loan_before.assign(n, 0);  // +0x14A bit 0 before the returns: no morale step for a player who was on loan
  for (size_t i = 0; i < n; ++i) rep.on_loan_before[i] = w.players[i].f14a & 1;
  // 0a. MLDay_Players_ClearStatusBits45 (0x14156BE90) on an event 3 day, before the day's work: +0x13C bits 4 and 5 ("moved") go, and the players who
  // move on this day get them again and keep them (three captured switches: 142 of 142 movers, none of 48,130 others, none of 1,205 returned
  // loans). The search index drops every record that has them. With the agents' search off they are cleared after the build, as its references have it.
  if (agent_transfers) for (size_t i = 0; i < n; ++i) if (i < w.dev.size() && w.dev[i].present) w.players[i].w13c &= ~0x30u;
  // 1. Loan returns (return_loans_with: the 30 June loans come back on 1 July). They come before the renewals (correction C1,
  // 2026-11-19): the renewal prices a returnee at his owner's club. Probe 48 replay: 124 of 124 renewed returnees get the game's wage and
  // the 1,607 logged Below(3) draws all fall on the right players; with the renewals first, 0 of 8 and 1,564 of 1,600. confirmed.
  const auto user_leaver = detail::emergency_hook(w, t, rng, club_of, rep.unsupported);
  rep.loans_returned += return_loans_with(w, club_of, w.date, t.rating, user_leaver);
  // 0. The CPU agents' renewals (ComAgent_RenewContracts, run from ComAgent_DailyWork on the day of event 3), the first draws of the
  // switch: exact rule and order (renewal.h; the club tiers are the one part a capture cannot check). Without the tables the fitted
  // model of step 5 runs instead.
  const bool exact_renew = t.renew.loaded && t.rating.complete() && w.dev.size() == n;
  if (exact_renew) {
    const auto r = renew_contracts(w, t, make_date(int(w.date & 0xFFFF), 7, 1), true, {}, rng);
    rep.renewed += r.renewed;
  }
  // 6. Departures, before the CPU deals: Retirement_PostPlayerLeaves (0x140FD0F20, read) posts 0x10C0010 for every record with +0x13C
  // bit 26, and TransferManager_OnPlayerLeaves (0x140F153B0, read) removes the player from his club (MLTransfer_Player_RemoveFromTeam, so
  // the mode 1 lineup repair runs). Probe 42's switch day: the 775 departures run before the first deal removal (then 43 deal removals,
  // 10 youth departures, 1,413 deal removals). Only the removal moves here; who is replaced and who is left as a free record is decided
  // after the build (run_season_switch_post), which sees the departed players at the clubs they left (rep.departed). No draws.
  // The 30 June call is Retirement_PostPlayerLeaves(1) (event 0xF): only records whose Competition_Team_IccEligible (of team slot 0, the
  // user club's when it is invalid) is 1 (read 2026-11-29, 0x140FD10D0), so the other clubs' players flagged by the 30 June roll stay
  // for their 31 December departure. Without the 30 June roll in the world (synthetic) every flagged record leaves.
  {
    const Team* ut = detail::manager_team(w);
    const bool user_icc = ut && icc_eligible(w, t, ut->handle);
    rep.summer_gate.assign(n, 0);
    for (uint32_t idx = 0; idx < n; ++idx)
      if (w.dev[idx].present && (w.players[idx].w13c >> 26 & 1))
        rep.summer_gate[idx] = club_of[idx] >= 0 ? icc_eligible(w, t, w.teams[size_t(club_of[idx])].handle) : user_icc;
  }
  if (const FlagMode fm = flag_mode(w, club_of); fm.flags)
    for (uint32_t idx = 0; idx < n; ++idx) {
      const Player& p = w.players[idx];
      // A flagged record at no club gets the leave message too (Retirement_PostPlayerLeaves posts for every flagged record; its gate is
      // then the user club's IccEligible), and TransferManager_OnPlayerLeaves frees it all the same: its only early return is an invalid
      // player ref (decompile 0x140F153B0, session 94). C26b (2026-12-07): in both modes.
      if (!w.dev[idx].present || !(p.w13c >> 26 & 1)) continue;
      if (fm.after_30_june && !rep.summer_gate[idx]) continue;
      rep.departed.push_back({idx, club_of[idx]});
      // TransferManager_OnPlayerLeaves frees the record (player_leaves: state 4, bits 25-26 and the contract cleared, the bits 29-30
      // countdown set), in both modes (C26b; before, option off removed the player only). The post-build decision takes the departures
      // from rep.departed and their month from departed_month.
      rep.departed_month.push_back(uint8_t(p.contract_month));
      player_leaves(w, idx, club_of[idx] >= 0 ? size_t(club_of[idx]) : SIZE_MAX, t.rating);
      club_of[idx] = -1;
      if (w.players[idx].loan_owner == w.manager_club) user_leaver(idx);
    }
  // 7. The CPU agents' 1 July work after the renewals and the departures, before the build (probe 48 day 180: agents' draws before the
  // switch's development). Option off: the other switch-day deals of the behaviour model in their place.
  if (agent_transfers) {
    const auto a = pes::scout::run_agents_day(w, t, rng, w.date);
    rep.deals = a.deals.size();
    rep.agent_plans = a.plans;
    for (const std::string& i : a.issues) if (std::find(rep.agent_issues.begin(), rep.agent_issues.end(), i) == rep.agent_issues.end()) rep.agent_issues.push_back(i);
    return rep;
  }
  auto tw = transfer_world(w, t);
  const auto switch_deals = pes::transfer::run_switch_day(tw, rng);
  store_budgets(w, tw);
  rep.deals = apply_deals(w, t, switch_deals);
  return rep;
}

namespace {
// Player_ResetToYouth and what goes with it: the record becomes a new player of 16. Condition, stamina, the club he left (+0x160) and flag bit 3 of
// +0x14A stay as they are (2,974 replaced players of four captured switches). In the user's youth list he gets a training entry and
// state 3 (YouthManager_DrawPotential); elsewhere his state is written by the caller.
void reset_record(World& w, const MlTables& t, Xorshift128& rng, uint32_t idx, bool is_youth, std::vector<std::string>& unsupported) {
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
  Player& p = w.players[idx];
  p.growth = pes::team::regen_reset(g, p.age, p.growth, t.season_dev, t.rating, t.regen, w.dev[idx].f[0x30], rng);
  if (is_youth) {  // YouthManager_DrawPotential: a row of the squad meter, then MLUser_Player_InitTraining, the new youth-list player's training entry
    w.squad_meter.insert(idx, 20);
    std::string issue;
    training_init(w, idx, t.season_dev, t.training, rng, &issue);
    if (!issue.empty() && std::find(unsupported.begin(), unsupported.end(), issue) == unsupported.end()) unsupported.push_back(issue);
  }
  p.age_adj = int(int32_t(p.growth << 4) >> 28);
  for (int id : kAbilityIds) w.dev[idx].f[size_t(id)] = g[size_t(id)];
  detail::set_age(w, idx, 16);
  p.w13c &= ~(0x30u | 0xFFFu << 6 | 0xFu);
  set_morale(p, is_youth ? 50 : 40);
  if (is_youth) p.w13c |= 3u;
  // Player_ResetToYouth (0x141534CC0): u32 +0x150 = 0 and u16 +0x154 = 0 (phase, the four pair scores, progress), bucket cleared,
  // the mark (+0x140 bits 0-6) kept
  w.dev[idx].phase = 0;
  w.dev[idx].progress = 0;
  w.dev[idx].bucket = 0;
  w.dev[idx].pairs = {};
  p.stored_value = 0;  // +0x174: 0 on every record reset at the switch (probe 48, 816 of 816; writer not read); read by the agents' search only
  p.contract_year = 0; p.contract_month = 0;
}

// FUN_140EEA9C0 and the free-state handlers: f13c and wage from the reset record (probe 48: 803 of 805 wages, 805 of 805 f13c).
void signing_fields(World& w, const MlTables& t, uint32_t idx, int32_t club) {
  Player& p = w.players[idx];
  const int rating = rating_of(w, idx, t);
  p.f13c = signing_f13c(rating, w.dev[idx].f[0x30]);
  p.w13c = (p.w13c & ~(0xFFFu << 6 | 0x60000030u)) | p.f13c << 6;  // Player_SetSigningF13cAndTeam also clears bits 4, 5, 29, 30 (decompile, session 95)
  p.wage = wage_rule(w, idx, rating, club);
  w.dev[idx].state = int(p.w13c & 0xF);
}
}  // namespace

// YouthManager_PostPlayerLeaves (0x140FABF10): the youth list of `club`. The training entries of those who leave go before the new ones take
// theirs (FUN_140FABDB0; probe 48: the 18 youth-list removals precede the 20 allocations, b10/notes.md "session 83"; a first-team retiree with
// an entry is not in that capture: probable). The star is signed before the released players have left.
detail::YouthListChange detail::youth_list_intake(World& w, const MlTables& t, const Team& club, const std::vector<uint32_t>& youth,
                                                  const std::vector<uint32_t>& waiting, Xorshift128& rng, std::vector<std::string>& unsupported) {
  auto intake_player = [&](uint32_t idx) {
    std::array<int32_t, pes::team::kGetters> g;
    std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
    pes::team::IntakePlayer q;
    q.id = idx;
    q.rating = pes::team::position_rating(g, t.rating, 0xD, 2);
    q.cls = std::min(7, w.dev[idx].f[0x30]);
    q.user_loan = w.players[idx].loan_owner == club.handle;
    q.same_region = w.players[idx].f144 == uint32_t(club.country);
    q.flag19 = w.players[idx].f14a >> 3 & 1;  // +0x148 bit 19 = +0x14A bit 3
    return q;
  };
  std::vector<pes::team::IntakePlayer> listed, candidates;
  for (uint32_t idx : youth) listed.push_back(intake_player(idx));
  for (uint32_t idx : waiting) candidates.push_back(intake_player(idx));
  std::vector<uint8_t> ratings;
  for (uint32_t idx : club.roster) ratings.push_back(uint8_t(rating_of(w, idx, t)));
  for (uint32_t idx : waiting) user_player_gone(w, idx);
  YouthListChange out;
  const auto sign = [&](uint32_t idx, bool star) {
    reset_record(w, t, rng, idx, true, unsupported);
    signing_fields(w, t, idx, -1);
    out.picks.push_back(idx);
    // No message on the career's creation day, except about the star.
    if (star || is_invalid_date(w.season_start) || !date_before(w.date, w.season_start)) {
      World::Message m = player_message(w, msg::kYouthListed, idx);
      m.w28 = uint16_t(std::min(7, w.dev[idx].f[0x30]));
      post_message(w, m);
    }
  };
  auto in = pes::team::youth_intake(std::move(listed), std::move(candidates), pes::team::team_rating(ratings), pes::scout::ranking_byte(w, club.handle), rng,
                                    [&](uint32_t idx) { sign(idx, true); return intake_player(idx).rating; });
  for (uint32_t idx : in.release) user_player_gone(w, idx);
  for (uint32_t idx : in.pick) sign(idx, false);
  out.release = std::move(in.release);
  return out;
}

// Retirement_YouthPath's work for the records `retirees` (record order), shared by the summer switch and the 1 January step: the user's
// youth list first (YouthManager_PostPlayerLeaves 0x140FABF10, youth_intake.h), then the reset of every record to age 16 and its placement.
// club_of[idx] is the club whose Below(10) applies (-1 or the user club: freed without a draw); it is updated to the club that keeps the record.
// The released youth players are added to `retirees` (sorted again). Read 2026-11-13, 2026-11-15 and 2026-11-30 (decompile of 0x140FD1A30).
detail::YouthPathResult detail::youth_path(World& w, const MlTables& t, Xorshift128& rng, std::vector<uint32_t>& retirees, std::vector<int32_t>& club_of) {
  const size_t n = w.players.size();
  auto is_club = [](const Team& tm) { return is_club_team(tm); };
  auto erase_everywhere = [&](uint32_t idx) {
    for (Team& tm : w.teams) if (is_club_team(tm)) roster_remove(w, tm, idx, t.rating);  // not the national squads (as run_season_switch_post)
  };
  std::vector<uint8_t> regen(n, 0);
  for (uint32_t idx : retirees) regen[idx] = 1;
  YouthPathResult out;
  std::vector<uint32_t> kept, freed;
  std::vector<uint32_t> refused(n, kNoTeamSlot);  // per kept record whose club's offer ComAgent_Offer_Check refuses (squad full): that club
  // The user's youth list (YouthManager_PostPlayerLeaves, youth_intake.h; probe 48: the 20 picks, their order and the 11 released
  // equal the game's). The picks are reset first, with a potential-table draw each; the released youth players then retire like
  // the others (their parent club, +0x164, decides whether the Below(10) draw applies); every other retiree follows in record order.
  std::vector<uint8_t> done(n, 0);
  if (const Team* ut = w.user_team()) {
    std::vector<uint32_t> youth;
    for (uint32_t idx = 0; idx < n; ++idx)
      if (w.dev[idx].present && (w.players[idx].w13c & 0xF) == 3 && !regen[idx]) youth.push_back(idx);
    const YouthListChange in = youth_list_intake(w, t, *ut, youth, retirees, rng, out.unsupported);
    for (uint32_t idx : in.picks) {
      erase_everywhere(idx);
      club_of[idx] = -1;
      done[idx] = 1;
    }
    out.picks = in.picks.size();
    out.reset += in.picks.size();
    for (uint32_t idx : in.release) {
      retirees.push_back(idx);
      const uint32_t h = w.players[idx].club164;
      if (h != 0xFFFFFFFFu && (h & 0x3FFF) < w.teams.size() && w.teams[h & 0x3FFF].handle == h && is_club(w.teams[h & 0x3FFF])) club_of[idx] = int32_t(h & 0x3FFF);
    }
    std::sort(retirees.begin(), retirees.end());
  } else {
    for (uint32_t idx : retirees) user_player_gone(w, idx);
  }
  for (uint32_t idx : retirees) {
    if (done[idx]) continue;
    const int32_t from = club_of[idx];
    // The game frees a retiree of the user's club or without a club at once; only a CPU club's retiree draws (probe 48: 647 draws).
    const bool stay = from >= 0 && !w.teams[size_t(from)].user && rng.below(10) < 8;
    erase_everywhere(idx);
    Player& p = w.players[idx];  // the leave operation has cleared these; without retirement flags nobody went through it
    p.days_out = 0;
    p.loan_end = 0;
    p.f14a &= ~7u;
    reset_record(w, t, rng, idx, false, out.unsupported);
    (stay ? kept : freed).push_back(idx);
    club_of[idx] = stay ? from : -1;
    // A kept record is signed by its club unless its offer is refused (sign_kept_regen); a refused one is freed below.
    // +0x164 = the keeping club (probe 42, 30 June -> 1 July: 465 of 465 regens at a club; deals and loan returns leave it alone).
    if (stay && !sign_kept_regen(w, w.teams[size_t(from)], idx, t.rating, offer_value(w, t, idx, w.teams[size_t(from)].handle))) {
      refused[idx] = w.teams[size_t(from)].handle;
      club_of[idx] = -1;
    }
    ++out.reset;
  }
  std::sort(kept.begin(), kept.end());  // the game files the contracts and the free states in record order
  std::sort(freed.begin(), freed.end());
  for (uint32_t idx : kept) {  // FUN_140F302D0: an offer from his club (FUN_140F2A020) whose end is ComAgent_ContractLength's
    // The offer (and its ContractLength draw) is built before the check, so a refused record draws too.
    const uint32_t club = refused[idx] != kNoTeamSlot ? refused[idx] : w.teams[size_t(club_of[idx])].handle;
    const auto end = contract_offer_end(w, t, idx, club, w.date, rng);
    if (!end) throw std::logic_error("run_season_switch: calendar event 5 or 8, or the season month, missing for a regen's contract");
    if (refused[idx] != kNoTeamSlot) continue;
    Player& p = w.players[idx];
    p.contract_year = date_year(*end);
    p.contract_month = date_month(*end);
    ++out.placed;
  }
  // Retirement_YouthPath (0x140FD1A30, decompile session 136): after Retirement_SignKeptRegens it walks the kept map in key order; a
  // record whose slot-0 team is not its keeping club (the offer was refused) is appended to the freed vector, after the freed retirees,
  // and takes the same Below(2) free-state draw.
  for (uint32_t idx : kept) if (refused[idx] != kNoTeamSlot) freed.push_back(idx);
  for (uint32_t idx : freed) {
    Player& p = w.players[idx];
    p.w13c |= rng.below(2) == 0 ? 2u : 1u;
  }
  for (uint32_t idx : retirees) if (!done[idx]) signing_fields(w, t, idx, club_of[idx]);
  return out;
}

// The part of the switch after the build. Club membership is read again: the development's user-club skip and the retirees' clubs see the
// squads after the step's moves (season_development_test: the user's players who left before the development are developed).
void run_season_switch_post(World& w, const MlTables& t, Xorshift128& rng, SwitchReport& rep, const std::array<int, 2>* finance_draws,
                            bool keep_objectives) {
  const size_t n = w.players.size();
  auto is_club = [](const Team& tm) { return is_club_team(tm); };
  std::vector<int32_t> club_of(n, -1);
  for (size_t k = 0; k < w.teams.size(); ++k)
    if (is_club(w.teams[k])) for (uint32_t idx : w.teams[k].roster) if (club_of[idx] < 0) club_of[idx] = int32_t(k);
  for (const auto& [idx, club] : rep.departed)  // the departed players count at the clubs they left (the decision below, the regens' clubs)
    if (idx < n && club_of[idx] < 0) club_of[idx] = club;
  auto erase_everywhere = [&](uint32_t idx) {
    for (Team& tm : w.teams) if (is_club_team(tm)) roster_remove(w, tm, idx, t.rating);  // not the national squads: they keep their 23 records when a record is moved or reset (probes 38 to 49: 2,346 entries in every dump)
  };
  std::vector<uint8_t> on_loan = rep.on_loan_before;
  on_loan.resize(n, 0);
  const bool exact_renew = t.renew.loaded && t.rating.complete() && w.dev.size() == n;
  // 2. Retirement. The game decides before the switch and keeps the decision in +0x13C bit 26; the departures (pre part) freed the flagged
  // records through the leave operation, which set the bits 29-30 countdown, and Retirement_YouthPath's loops below pick the records to
  // reset (C26b). Club players with a winter contract (month 1) get the flag on 30 June for the 1 February window: they do not leave now.
  // Without any flag in the world (synthetic data) the age model decides.
  std::vector<int8_t> dep_month;  // the departed records, freed by player_leaves (flag_mode)
  if (!rep.departed_month.empty()) {
    dep_month.assign(n, -1);
    for (size_t i = 0; i < rep.departed.size() && i < rep.departed_month.size(); ++i)
      if (rep.departed[i].first < n) dep_month[rep.departed[i].first] = int8_t(rep.departed_month[i]);
  }
  const FlagMode fm = flag_mode(w, club_of, dep_month);
  const bool flags = fm.flags, after_30_june = fm.after_30_june;
  std::vector<uint32_t> retirees, left;
  // Retirement_PostPlayerLeaves(1)'s gate was applied by the departures before the build (run_season_switch_pre, rep.summer_gate).
  // Without flags the age model decides, weighted by rating (RetireScale: the game's flagged players are the lower-rated of their age; ours, calibrated).
  pes::team::RetireScale age_scale;
  if (!flags && t.rating.complete())
    for (uint32_t idx = 0; idx < n; ++idx) if (w.dev[idx].present && club_of[idx] >= 0 && w.players[idx].age >= 27) age_scale.add(w.players[idx].age, rating_of(w, idx, t));
  const Team* youth_ut = detail::manager_team(w);
  const bool youth_user_icc = youth_ut && icc_eligible(w, t, youth_ut->handle);
  for (uint32_t idx = 0; idx < n; ++idx) {
    if (!w.dev[idx].present) continue;
    const Player& p = w.players[idx];
    // With flags (C26b): Retirement_YouthPath 0x140FD1A30 loop 1 lowers a non-zero bits 29-30 count on every state-4 record, loop 2
    // takes every state-4 record whose count is 0 (FINDINGS 2026-11-30 T7d-4, session 95). The leave operation set the count (0: the
    // record is replaced now; 2, f[0x30] > 4: it stays a free record for a year; 3: the user club's loanee). Probe 47 11 -> 12: 792 of
    // 792 regens count 0, 23 of 23 unreplaced count 2 -> 1.
    bool retire = false;
    if (flags) {
      Player& q = w.players[idx];
      if ((q.w13c & 0xF) == 4) {
        if (q.w13c & 0x60000000u) q.w13c -= 0x20000000u;  // loop 1
        retire = !(q.w13c & 0x60000000u);                   // loop 2: count 0 after loop 1
        if (!retire && idx < dep_month.size() && dep_month[idx] >= 0) left.push_back(idx);  // freed by this switch, not replaced
      }
    } else {
      retire = club_of[idx] >= 0 && pes::team::retires(p.age, rng, p.age >= 27 && t.rating.complete() ? age_scale.of(p.age, rating_of(w, idx, t)) : 1.0);
    }
    // Retirement_PostPlayerLeaves(1) (0x140FD0F20, read session 135) also posts the leave message for a record in state 3 (+0x13C & 0xF)
    // of age 20 or more (9 of 9 on probe 42, all unrostered youth without contract): the youth pool's overage players. Only when the
    // call's gate holds (Competition_Team_IccEligible of slot 0, the manager's club when none, is 1; the others wait for the 31 December
    // call, winter_switch) and no mode-0 queued deal holds the player (Transfer_PlayerHasQueuedDeal 0x140EE9F10).
    if (!retire && (p.w13c & 0xF) == 3 && p.age >= 20 &&
        (club_of[idx] >= 0 ? icc_eligible(w, t, w.teams[size_t(club_of[idx])].handle) : youth_user_icc) && !queued_deal_of(w.deals, idx))
      retire = true;
    if (retire) retirees.push_back(idx);
  }
  std::vector<uint8_t> regen(n, 0);
  for (uint32_t idx : retirees) regen[idx] = 1;
  // 3. Development of every other record in use, and the season's small state changes of a kept player: morale + 1 for CPU club players
  // not on loan (+0x14A bit 0; 14,808 of 14,870; the user club's morale follows its results, non-club players keep theirs), +0x13C bits 4 and
  // 5 cleared (632 of 660 changes). probable.
  // With the exe's tables the game's rule runs (ML_Player_SeasonDevelop, 0x1412DD510, exact per player: season_development_test): every
  // record in use, in record order, except states 5 and 6 and the user club's players and unplaced state-3 records (which the game
  // skips unless they retire), retirees included since the game develops them before it replaces them. Without the tables: the fitted model.
  const bool exact = t.season_dev.complete();
  // The CPU agents re-sign contracts with the rating the abilities had before the season's development (probe 48: 5009 of 5029 wages).
  std::vector<uint8_t> pre_rating(n, 0);
  if (t.rating.complete())
    for (uint32_t idx = 0; idx < n; ++idx) if (w.dev[idx].present && club_of[idx] >= 0) pre_rating[idx] = uint8_t(rating_of(w, idx, t));
  for (uint32_t idx = 0; idx < n; ++idx) {
    if (!w.dev[idx].present) continue;
    const int state = int(w.players[idx].w13c & 0xF);
    if (exact) {
      if (state == 5 || state == 6) continue;
      const bool skip = !regen[idx] && (state == 3 || (club_of[idx] >= 0 && w.teams[size_t(club_of[idx])].user));
      if (!skip) {
        auto d = to_dev(w, idx);
        const Player& pp = w.players[idx];
        pes::team::apply_season_development_exact(d, t.season_dev, pp.age_adj, pp.growth, w.dev[idx].f[0xD] != 0, rng);
        from_dev(w, idx, d);
      }
    }
    if (regen[idx]) continue;
    if (!exact) {
      auto d = to_dev(w, idx);
      pes::team::apply_season_development(d, rng);
      from_dev(w, idx, d);
    }
    ++rep.developed;
    Player& p = w.players[idx];
    if (!on_loan[idx] && club_of[idx] >= 0 && !w.teams[size_t(club_of[idx])].user) set_morale(p, std::min(100, p.morale + 1));
    if (!w.agents.index.built) p.w13c &= ~0x30u;  // search off; otherwise cleared before the day's work (run_season_switch_pre)
  }
  for (uint32_t idx : left) {
    Player& p = w.players[idx];
    erase_everywhere(idx);
    club_of[idx] = -1;
    p.contract_year = 0; p.contract_month = 0;
    p.w13c = (p.w13c & ~((1u << 26) | 0xFu)) | 4u;
    w.dev[idx].state = 4;
  }
  drop_skill_targets(w);
  // 4. Winter retirement flags for the 1 February window, rolled on 30 June (probe 42: 562 of the 6,251 month-1 club
  // players, from 7 % at 27 to 38 % at 36, none under 26). Rolled here when the world does not hold them yet.
  if (!after_30_june) {
    pes::team::RetireScale winter_scale;  // by rating as the summer flag (see RetireScale)
    auto candidate = [&](uint32_t idx) { return w.dev[idx].present && !regen[idx] && club_of[idx] >= 0 && w.players[idx].contract_month == 1 && w.players[idx].age >= 26; };
    if (t.rating.complete()) for (uint32_t idx = 0; idx < n; ++idx) if (candidate(idx)) winter_scale.add(w.players[idx].age, rating_of(w, idx, t));
    for (uint32_t idx = 0; idx < n; ++idx) {
      Player& p = w.players[idx];
      if (!candidate(idx)) continue;
      const double sc = t.rating.complete() ? winter_scale.of(p.age, rating_of(w, idx, t)) : 1.0;
      if (double(rng.below(1000)) < std::min(450, 35 * (p.age - 25)) * sc) p.w13c |= 1u << 26;
    }
  }
  // 5. Contract renewals of CPU clubs (behaviour model, probe 42: 2,700 of 8,700 summer and 600 of 6,250 winter contracts
  // that were not retiring were extended): see kRenewPct. The user club's contracts are not touched (the user decides).
  if (!exact_renew) for (Team& tm : w.teams) {
    if (!is_club(tm) || tm.user) continue;
    for (uint32_t idx : tm.roster) {
      Player& p = w.players[idx];
      if (regen[idx] || club_of[idx] != int32_t(&tm - w.teams.data()) || p.contract_year == 0) continue;
      const int yl = p.contract_year - w.year, mi = p.contract_month == 8 ? 0 : p.contract_month == 1 ? 1 : -1;
      if (yl < 0 || yl > 2 || mi < 0) continue;
      const int band = p.age < 23 ? 0 : p.age < 27 ? 1 : p.age < 31 ? 2 : 3, young = p.age < 27 ? 0 : 1;
      if (int(rng.below(100)) >= kRenewPct[mi][yl][(p.f14a >> 1) & 1][band]) continue;
      const auto& wt = kRenewExt[mi][yl][young];
      int tot = 0;
      for (int v : wt) tot += v;
      int x = tot ? int(rng.below(uint32_t(tot))) : 0, add = 1;
      for (int j = 0; j < 5; ++j) { if (x < wt[j]) { add = j + 1; break; } x -= wt[j]; }
      p.contract_year += add;
      if (p.wage > 0 && t.rating.complete()) p.wage = wage_rule(w, idx, pre_rating[idx], club_of[idx]);  // the wage rule, probe 48: 5009 of 5029
      ++rep.renewed;
    }
  }
  // 6. Regens. With the exe's tables the game's order runs (YouthManager_PostPlayerLeaves 0x140FABF10, Retirement_YouthPath 0x140FD1A30 and
  // the reset 0x141534CC0, read 2026-11-13 and 2026-11-15; regen_test and youth_intake_test on probes 42, 47 and 48): the user's youth list
  // first (youth_intake.h: 20 picks reset with potential draws, 11 young players released and replaced like retirees), then per retiree in
  // record order one Below(10) for a CPU club's player (8 and 9 send him to the free list, the rest keep him at his club) and the reset's
  // Below(100); then one Below(3) contract draw per player kept at a club (record order), then one Below(2) per free player (state 2 on 0,
  // else 1). The record keeps the retiree's name and is reset to age 16 (regen_reset). Not modelled: the star pick of the intake (a class
  // 6 or 7 retiree), the few kept players the game turns into free ones.
  // Wage and f13c: the game's rule (finance.h player_value, signing_f13c). Without the tables nobody is replaced and the report says so.
  const bool exact_regen = t.regen.complete() && t.season_dev.complete() && t.rating.complete();
  if (exact_regen) {
    // Retirement_YouthPath keeps a record at its +0x164 club, not the club it left (probe 42: 38 of 404 kept regens and probe 48: 54 of
    // 453 at a +0x164 that is not the club left, none at the club left otherwise; t7/scripts/summer164.py); none when +0x164 is invalid
    // or the manager's club (EditData_FindTeamByKind(3)).
    const Team* mt = detail::manager_team(w);
    for (uint32_t idx : retirees) {
      const Team* c = w.team_of(w.players[idx].club164);
      club_of[idx] = c && c != mt && is_club(*c) ? int32_t(c - w.teams.data()) : -1;
    }
    const auto yp = detail::youth_path(w, t, rng, retirees, club_of);
    rep.retired += yp.reset;
    rep.regens_placed += yp.placed;
    rep.youth_picks += yp.picks;
    rep.unsupported.insert(rep.unsupported.end(), yp.unsupported.begin(), yp.unsupported.end());
  } else {
    rep.unsupported.push_back("season switch: the exe's regen tables are not loaded; the retired players are not replaced");
  }
  rep.retired_ids = std::move(retirees);
  rep.left_ids = std::move(left);
  // The coach market, with the last draws of the game's step (probe 48: 42 draws right after Retirement_YouthPath's).
  manager_offers_day(w, t, w.date, rng);
  if (date_year(w.date) != kFirstCareerYear) coach_market_day(w, t, rep.coach_market, w.date, rng);
  // The money of the squad the switch leaves (probes 42 and 48: the squad income equals the transfer budget's rise).
  switch_finance(w, t, finance_draws, rng, keep_objectives);  // by value: its two draws leave the other draws of the switch where they were
}

SwitchReport run_season_switch(World& w, const MlTables& t, Xorshift128& rng, const std::array<int, 2>* finance_draws) {
  SwitchReport rep = run_season_switch_pre(w, t, rng);
  run_season_switch_post(w, t, rng, rep, finance_draws);
  return rep;
}

}  // namespace pes::ml
