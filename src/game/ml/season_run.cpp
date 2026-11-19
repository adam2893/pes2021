#include "ml/season_run.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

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
    const int year = int(w.date & 0xFFFF);
    const int64_t today = day_number(w.date);
    const int64_t july1 = day_number(make_date(year + (today >= day_number(make_date(year, 7, 1)) ? 1 : 0), 7, 1));
    const int64_t cut = std::min(july1, end);
    MlOptions o = opt;
    o.stop_date = 0;
    const int64_t nx = next_stop_day(w, today);
    if (nx <= 0 || nx > cut) o.stop_date = date_from_day_number(cut);
    const uint32_t from = w.date;
    emit({RunStage::BeforeStep, from, o.stop_date});
    DayReport day;
    run_day(w, t, rng, &day, o);
    ++rep.steps;
    const int64_t now = day_number(w.date);
    if (now <= today) throw std::runtime_error("run_until: a day step did not advance the date");
    {
      RunEvent e{RunStage::AfterDay, from, w.date};
      e.day = &day;
      emit(e);
    }
    // The summer window: one model day per calendar day the step passed, 2 July to 31 August (1 July runs after the switch).
    size_t deals = 0;
    const int64_t j = day_number(make_date(int(w.date & 0xFFFF), 7, 1));
    for (int64_t d = std::max<int64_t>(today + 1, j + 1); d <= now && d <= j + 61; ++d) deals += run_preseason_day(w, t, int(181 + (d - j)), rng);
    rep.preseason_deals += deals;
    {
      RunEvent e{RunStage::AfterStep, from, w.date};
      e.day = &day;
      e.preseason_deals = deals;
      emit(e);
    }
    if ((w.date >> 16 & 0xFF) == 7 && (w.date >> 24) == 1) {
      emit({RunStage::SeasonEnd, w.date, w.date});
      SwitchReport sw = run_season_switch_pre(w, t, rng);
      const auto keys = season_team_keys(w, t);  // the cup sort sees the squads after the step's moves, before the development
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
      run_season_switch_post(w, t, rng, sw);
      {
        RunEvent e{RunStage::SwitchDone, w.date, w.date};
        e.sw = &sw;
        e.build = &br;
        emit(e);
      }
      const size_t first = run_preseason_day(w, t, 181, rng);  // 1 July is day index 181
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
