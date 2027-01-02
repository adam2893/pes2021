#include "ml/season_run.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "ml/ml_day_internal.h"
#include "ml/user_renewal.h"
#include "scout/club_pass.h"
#include "scout/player_search.h"

namespace pes::ml {

const char* run_stage_name(RunStage s) {
  switch (s) {
    case RunStage::BeforeStep: return "before_step";
    case RunStage::AfterDay: return "after_day";
    case RunStage::AfterStep: return "after_step";
    case RunStage::SeasonEnd: return "season_end";
    case RunStage::BeforeBuild: return "before_build";
    case RunStage::AfterBuild: return "after_build";
    case RunStage::SwitchDone: return "switch_done";
    case RunStage::SeasonStart: return "season_start";
  }
  return "?";
}

RunReport run_until(World& w, const MlTables& t, pes::competition::Xorshift128& rng, uint32_t until, const MlOptions& opt,
                    const RunObserver& observe, size_t max_steps) {
  RunReport rep;
  auto emit = [&](const RunEvent& e) { if (observe) observe(e, std::as_const(w), std::as_const(rng)); };
  const int64_t end = day_number(until);
  while (day_number(w.date) < end && rep.steps < max_steps) {
    if (opt.objective_cycle && !opt.scene_answer && (!opt.person_plays || stands_at_stop(w)) && (rep.waiting_scene = next_scene(w, t, rep.scenes)) >= 0) break;
    const int year = int(w.date & 0xFFFF);
    const int64_t today = day_number(w.date);
    const int64_t july1 = day_number(make_date(year + (today >= day_number(make_date(year, 7, 1)) ? 1 : 0), 7, 1));
    const int64_t cut = std::min(july1, end);
    MlOptions o = opt;
    o.stop_date = 0;
    o.summer_days_follow = true;
    const int64_t nx = next_stop_day(w, t.competitions, today);
    if (nx <= 0 || nx > cut) o.stop_date = date_from_day_number(cut);
    const uint32_t from = w.date;
    emit({RunStage::BeforeStep, from, o.stop_date});
    DayReport day;
    const bool august_step = w.august_start;  // as the step starts (ML_DayDriver's saved copy; ml_day.cpp run_day)
    run_day(w, t, rng, &day, o);
    if (day.must_choose_club) {
      rep.must_choose_club = true;
      break;
    }
    ++rep.steps;
    const int64_t now = day_number(w.date);
    if (now <= today) throw std::runtime_error("run_until: a day step did not advance the date");
    {
      RunEvent e{RunStage::AfterDay, from, w.date};
      e.day = &day;
      emit(e);
    }
    // The summer window: one model day per calendar day the step passed, 2 July to 31 August (1 July runs after the switch).
    // Not while the August-start flag was set as the step began: the game's CPU agent pass (ComAgent_DailyClubPass in
    // MLDay_TrackerComponentsStep) is in ML_DayDriver's region D1, skipped then (session 133). The approximate model's days stand in for the
    // agent pass, so the gate is behavioural there and exact for T7.
    size_t deals = 0;
    const int64_t j = day_number(make_date(int(w.date & 0xFFFF), 7, 1));
    const auto due_deals = [&](uint32_t date) { detail::due_deals(w, t, date, rng, day.deals, day.unsupported, opt.person_plays); };
    for (int64_t d = std::max<int64_t>(today + 1, j + 1); !august_step && d <= now && d <= j + 61; ++d) {
      const auto manager_day = [&] {  // after the clubs' agents of the day
        manager_offers_day(w, t.competitions, date_from_day_number(d), rng);
        due_deals(date_from_day_number(d));
        coach_moves_day(w, t, date_from_day_number(d), rng);
      };
      if (!opt.agent_transfers) {
        // "1st window transfers" Disabled: the game's agents only fill short squads, on the days it stops for the user (probe 115, career 3).
        if (first_window_open(w, date_from_day_number(d)).value_or(true)) deals += run_preseason_day(w, t.development, int(181 + (d - j)), rng);
        else if (d == now) deals += pes::scout::run_creation_club_pass(w, t, rng).deals.size();
        manager_day();
        continue;
      }
      const auto a = pes::scout::run_agents_day(w, t, rng, date_from_day_number(d));
      deals += a.deals.size();
      day.offers_posted += a.posted_incoming;
      day.agent_plans.insert(day.agent_plans.end(), a.plans.begin(), a.plans.end());
      for (const std::string& s : a.issues) if (std::find(day.agent_issues.begin(), day.agent_issues.end(), s) == day.agent_issues.end()) day.agent_issues.push_back(s);
      manager_day();
    }
    // The step that reaches the season start of an August-start career (the flag is clear again): ComAgent_DailyClubPass (0x140F2EAF0) runs
    // with window status 2, because today is the setup's stop date +0x1789474. The same pass as a January career's creation day, with either
    // transfer model. exact: the 25 CPU moves and the generator of probe 115's 1 August 2020 (season_start_club_pass_test).
    if (august_step && !w.august_start) {
      const auto c = pes::scout::run_creation_club_pass(w, t, rng);
      deals += c.deals.size();
      if (opt.agent_transfers) {  // the agent's persistent index keeps this pass's players marked until its next rebuild
        pes::scout::Searcher index(w, t, rng);
        for (const auto& cs : c.searches) for (const auto& r : cs.results) index.mark_used(r.player);
      }
      for (const std::string& s : c.issues) if (std::find(day.agent_issues.begin(), day.agent_issues.end(), s) == day.agent_issues.end()) day.agent_issues.push_back(s);
    }
    if (now > j && now <= j + 61) {
      if (august_step) due_deals(w.date);
      detail::station_day(w, day.deals);
    }
    rep.preseason_deals += deals;
    {
      RunEvent e{RunStage::AfterStep, from, w.date};
      e.day = &day;
      e.preseason_deals = deals;
      emit(e);
    }
    if (season_switch_day(w.date)) {
      emit({RunStage::SeasonEnd, w.date, w.date});
      SwitchReport sw = run_season_switch_pre(w, t, rng, opt.agent_transfers);
      detail::due_deals(w, t, w.date, rng, sw.user_deals, sw.unsupported, opt.person_plays);
      const auto keys = season_team_keys(w, t.development);  // the cup sort sees the squads after the step's moves, before the development
      {
        RunEvent e{RunStage::BeforeBuild, w.date, w.date};
        e.keys = &keys;
        e.sw = &sw;
        emit(e);
      }
      const SeasonBuildReport br = run_season_build(w, t, rng, &keys);
      {
        RunEvent e{RunStage::AfterBuild, w.date, w.date};
        e.sw = &sw;
        e.build = &br;
        emit(e);
      }
      run_season_switch_post(w, t, rng, sw, nullptr, opt.objective_cycle);
      detail::station_day(w, sw.user_deals);
      {
        RunEvent e{RunStage::SwitchDone, w.date, w.date};
        e.sw = &sw;
        e.build = &br;
        emit(e);
      }
      // 1 July's agents ran inside run_season_switch_pre (MlOptions::agent_transfers); otherwise the model's first window day.
      const size_t first = opt.agent_transfers ? sw.deals : run_preseason_day(w, t.development, 181, rng);  // 1 July is day index 181
      ++rep.switches;
      rep.preseason_deals += first;
      RunEvent e{RunStage::SeasonStart, w.date, w.date};
      e.preseason_deals = first;
      emit(e);
    }
  }
  return rep;
}

}  // namespace pes::ml
