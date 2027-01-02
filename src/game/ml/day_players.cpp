// What the matches and the days between them do to the players, and how the next match of a person is prepared: the parts of the day that a career
// (ml_day.cpp) and the competitions outside one (competition_day.cpp) have in common. Each says what the original calls it.
#include <algorithm>
#include <array>
#include <tuple>
#include <utility>

#include "ml/career_formations.h"
#include "ml/match_exchange.h"
#include "ml/match_weather.h"
#include "ml/messages.h"
#include "ml/ml_day_internal.h"
#include "ml/morale.h"
#include "ml/popularity_awards.h"
#include "ml/squad.h"
#include "ml/standings_world.h"
#include "team/condition.h"
#include "team/injury.h"

namespace pes::ml::detail {
namespace {

bool his_side(const World& w, uint32_t handle) {  // his club or his national team (0x14151ADC0)
  const Team* team = w.team_of(handle);
  return team && team->user;
}

}  // namespace

void match_over(DayCtx& ctx, Match& m) {
  World& w = ctx.w;
  m.played = true;
  ++ctx.R.matches_played;
  update_competition_slots(w, m, SlotUpdateSource::Record);  // Competition_TeamSlot_UpdateFromRecord (call site in the match post not read)
  // A first leg feeds its return leg with the first-leg goals.
  if (m.rules.leg == 0)
    for (Match& n : w.matches)
      if (legs_of_one_tie(m, n)) {
        n.rules.first_home = m.goals.away + m.goals.et_away;
        n.rules.first_away = m.goals.home + m.goals.et_home;
      }
}

// After the user's match (0x1412FD680, sim thread) the CPU opponent's stamina is back at 100: probe 44 days 214,
// 216 and 219, every opponent player below 100 the day before is at 100 the day after.
// In a match of his national team the opponent's players who belong to his club are left out (0x1412FD680, static).
// shortcut: the interim post-match write (record 850: 32) is not modelled.
void rest_opponent(World& w, const Match& m) {
  for (const Team* tm : {w.team_of(m.home), w.team_of(m.away)})
    if (!tm->user)
      for (uint32_t idx : tm->roster)
        if (w.players[idx].team0 != w.manager_club) w.players[idx].stamina = 100;
}

void simulate_match(DayCtx& ctx, Match& m, bool his_match) {
  World& w = ctx.w;
  const MlTables& t = ctx.t;
  pes::competition::Xorshift128& rng = ctx.rng;
  const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
  ctx.block(Block::Match, m.record, [&] {
    // Lineup_IsTodaysUserMatch (0x1415042F0): the CPU side of the user club's match of the day searches with the user-match flag
    // (probe 67: equal to the emulated Team_AutoSelectLineup on both captured user matches and three perturbed lineups).
    auto sh = sim_team(w, *h), sa = sim_team(w, *a);
    sh.user_match = sh.cpu && his_match;
    sa.user_match = sa.cpu && his_match;
    const auto out = pes::match::sim_cpu_match(sh, sa, m.rules, t.development.rating, rng, extra_time_away_goals(w, m));
    store_report(w, m, simulated_report(out, *h, *a));
    for (const auto& [side, tm, rolls] : {std::tuple{0, h, &out.rolls_home}, std::tuple{1, a, &out.rolls_away}})
      for (size_t k = 0; k < rolls->size(); ++k) {
        const auto& xi = m.lineup[side];
        const bool played = std::find(xi.begin(), xi.end(), tm->roster[k]) != xi.end();
        after_match_morale(w, t, tm->roster[k], played, (*rolls)[k]);
        after_match_loan(w, m, *tm, tm->roster[k], played);
      }
    // +0x13C >> 6 & 0xFFF rises by one per step for every player who played (flag +0xC bit 22) in a match dated in the step,
    // capped at 3000: probe 44, 1,737 of 1,738 players on one step, the other at the cap (confirmed, 7 steps). Code not found.
    // shortcut: the final XI stands for the entries flagged as played; players substituted off are not tracked.
    for (const auto& side : m.lineup)
      for (uint32_t idx : side) {
        add_popularity(w.players[idx], 1);
        if (h->national) add_cap(w.players[idx]);
      }
    // Team_AutoSelectLineup writes the CPU side's starters into its formation slot map (slots 0..10), which later
    // readers of the day (the weekly roll's XI flag) see.
    for (auto [tm, st] : {std::pair<Team*, const std::array<int, 11>*>{w.team_of(m.home), &out.start_home},
                          std::pair<Team*, const std::array<int, 11>*>{w.team_of(m.away), &out.start_away}})
      if (tm && !tm->user) {
        set_starters(*tm, *st);
        finalise_lineup(w, *tm, sim_team(w, *tm), t.development.rating);
      }
  });
}

// Player_PostMatchStaminaLoss: only the user club loses stamina, before the day's fatigue roll (probe 40 days 149
// and 177: the roll counts the XI). shortcut: the stored XI plays 90 minutes and nobody else plays.
void tire_players(World& w, const Match& m) {
  for (const Team* tm : {w.team_of(m.home), w.team_of(m.away)})
    if (tm->user)
      for (size_t k = 0; k < 11; ++k)
        if (tm->slots[k] < tm->roster.size()) {
          const uint32_t idx = tm->roster[tm->slots[k]];
          w.players[idx].stamina = pes::team::post_match_stamina(w.players[idx].stamina, 90, w.dev[idx].f[0] == 0);
        }
}

void injuries_day(DayCtx& ctx, int days, uint32_t reached) {
  World& w = ctx.w;
  pes::competition::Xorshift128& rng = ctx.rng;
  DayReport& R = ctx.R;
  std::vector<bool> healed(w.players.size());  // the function's own list: a player back on this day is left out of its fatigue roll
  for (uint32_t idx = 0; idx < w.players.size(); ++idx) {
    Player& p = w.players[idx];
    const bool out = p.days_out != 0;
    p.days_out = pes::team::injury_countdown(p.days_out, days);
    healed[idx] = out && p.days_out == 0;
    if (!healed[idx] || p.team0 != w.manager_club) continue;
    World::Message m = player_message(w, msg::kInjuryHealed, idx);
    m.date = reached;
    post_message(w, m);
  }
  // Player_InjuryCountdown's fatigue roll: every club side (team +0x420 & 0x1C000000 clear), every available player
  // below 100 stamina, Below(100) < int(((100 - st) * ((2 - res) * 0.15 + 0.33) + 0.7 - injured * 0.2) * days * 0.01)
  // in float32 -> out for Below(13) + 7 days. probe 38/39/40: roll counts equal the log in 25 of 30 spans.
  // The injured count runs over all teams in order (the decompile never resets it per team): each team adds its
  // injured players before its rolls, each hit adds one.
  std::vector<std::pair<uint32_t, int>> roll;  // player, team-start marker (-1 = not first) and its injured count
  for (const Team& tm : w.teams) {
    if (tm.non_club) continue;
    int injured = 0;
    for (uint32_t idx : tm.roster) injured += w.players[idx].days_out != 0;
    bool first = true;
    for (uint32_t idx : tm.roster)
      if (w.players[idx].days_out == 0 && !healed[idx] && w.players[idx].stamina < 100) { roll.push_back({idx, first ? injured : -1}); first = false; }
    if (first && injured) roll.push_back({UINT32_MAX, injured});  // a team that only adds to the count
  }
  bool any = false;
  for (auto& r : roll) any = any || r.first != UINT32_MAX;
  if (ctx.present(Block::Injury, any)) ctx.block(Block::Injury, 0, [&] {
    int total = 0;
    for (auto [idx, add] : roll) {
      if (add > 0) total += add;
      if (idx == UINT32_MAX) continue;
      Player& p = w.players[idx];
      const float f = ((float(100 - p.stamina) * ((2.0f - float(w.dev[idx].f[0x29])) * 0.15f + 0.33f) + 0.7f) -
                       float(total) * 0.2f) * float(days) * 0.01f;
      if (int(rng.below(100)) < int(f)) {
        p.days_out = int(rng.below(13)) + 7;
        // FUN_14150F7D0's injury type: one more draw (probe 75 confirmed the stored days); only the messages carry it.
        World::Message m = player_message(w, msg::kInjury, idx);
        m.w28 = uint16_t(pes::team::injury_type(p.days_out, rng));
        m.team = p.team0;
        m.w2c = m.date = reached;
        post_message(w, m);
        if (p.team0 == w.manager_club) { m.id = msg::kInjuryUser; post_message(w, m); }
        ++R.injuries; ++total;
      }
    }
  });
}

const Match* match_of_his(const World& w, uint32_t date) {
  const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.date == date && (his_side(w, x.home) || his_side(w, x.away)); });
  return m == w.matches.end() ? nullptr : &*m;
}

void condition_day(DayCtx& ctx, uint32_t date) {
  World& w = ctx.w;
  pes::competition::Xorshift128& rng = ctx.rng;
  DayReport& R = ctx.R;
  std::vector<uint32_t> handles;
  for (const Match& m : w.matches)
    if (m.date == date) handles.insert(handles.end(), {m.home, m.away});
  if (!handles.empty()) ctx.block(Block::Condition, 0, [&] {
    for (uint32_t h : handles) {
      Team* tm = w.team_of(h);
      if (!tm) continue;
      std::vector<pes::team::ConditionInput> in;
      for (uint32_t idx : tm->roster) in.push_back({w.players[idx].stamina, w.dev[idx].f[0x28]});
      const auto levels = pes::team::update_team_condition(in, rng);
      for (size_t k = 0; k < levels.size(); ++k) w.players[tm->roster[k]].cond = levels[k];
      ++R.cond_teams;
      R.cond_players += levels.size();
    }
  });
}

// ML_UserClub_DailyUpdate (0x14133092E), after the condition pass: the CPU opponent of the user's match on the
// pass date gets stamina = clamp(field 0x27 - 10 + 3 * days since the player's last played match, 0, 100); a
// player with no played match keeps his stamina. probe 44 day 218: 35 of 35 opponent players.
// shortcut: the gate byte EditData +0x1787A4E (also gating the duty stamina) is taken as set.
void opponent_stamina(World& w, const Match& m, uint32_t next_date) {
  const uint32_t opp = his_side(w, m.home) ? m.away : m.home;
  if (const Team* o = w.team_of(opp); o && !o->user)
    for (uint32_t idx : o->roster) {
      Player& p = w.players[idx];
      const uint32_t last = last_played_match(w, idx, next_date);
      if (!last) continue;
      const int64_t v = w.dev[idx].f[0x27] - 10 + 3 * (day_number(next_date) - day_number(last));
      p.stamina = int(v < 0 ? 0 : v > 100 ? 100 : v);
    }
}

// Before these draws ML_UserMatch_Prepare repairs the line-up of the manager's side (Team_AutoSelectLineup with the mode of formation byte +0x257, 0 as 1:
// then only who cannot play is replaced; read 2026-12-27). It stays so in the career: who was replaced is on the bench when he is back.
// shortcut: only where his matches are played; the simulated careers of the references lack it, a tracked defect (register row S1b-M3); without this condition in their next migration.
void prepare_match(DayCtx& ctx, const Match& m, uint32_t next_date) {
  World& w = ctx.w;
  const MlTables& t = ctx.t;
  pes::competition::Xorshift128& rng = ctx.rng;
  if (ctx.opt.play_match)
    for (const uint32_t h : {m.home, m.away})
      if (Team* side = w.team_of(h); side && side->user) choose_team_lineup(w, *side, t.development.rating, lineup_cap(w, m), true);
  ctx.block(Block::UserMatchRoll, 0, [&] {
    w.match_weather = match_weather(w, t, m, next_date, int(rng.below(100)));
    // shortcut: the simulated careers of the references lack this draw (register row S1b-M9), as they lack the repair above; with them in their next migration.
    const auto winter = match_in_winter(w, m, next_date);
    w.match_weather.winter = winter.value_or(ctx.opt.play_match && rng.below(kSouthernWinters) < kWintersOfNine);
    std::vector<uint32_t> ids(size_t(user_match_pass_ids(w, m)));
    pes::competition::shuffle_msvc(ids, rng);
    rng.below(3);
  });
}

}  // namespace pes::ml::detail
