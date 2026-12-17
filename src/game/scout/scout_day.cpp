// See scout_day.h.
#include "scout/scout_day.h"

#include "ml/date.h"
#include "ml/user_renewal.h"
#include "scout/club_plan.h"
#include "scout/scout_step.h"

namespace pes::scout {

uint32_t scout_list_next_day(uint32_t today) {
  int y = ml::date_year(today), m = ml::date_month(today), d = ml::date_day(today) + 1;
  if (d > ml::month_length(m)) { d = 1; ++m; }  // 0x140F1B8A0's table is month_length's (no leap day)
  if (m > 12) { m = 1; ++y; }
  return ml::make_date(y, m, d);
}

ScoutDayReport scout_day(ml::World& w, const ml::MlTables& t, bool stop_status_2, pes::competition::Xorshift128& rng) {
  ScoutDayReport rep;
  if (!w.scout) {
    rep.issues.push_back("scout day: no scout block in the World (seed World::scout); the check did not run");
    return rep;
  }
  // ComAgent_DailyWorkGate(today, 0) and EditData +0x17B5788 >= 0 (see the header's shortcuts).
  if (!w.scene_active) return rep;
  const std::optional<bool> open = ml::first_window_open(w, w.date);
  if (!open) {
    rep.issues.push_back("scout day: +0x1789488 clear and events 5 / 8 missing (Calendar_NextContractWindowEnd); the check did not run");
    return rep;
  }
  if (!*open) return rep;
  // ScoutComponent_CallerA (0x140F1DB90) runs ScoutComponent_Step on event-0x31 days at least 300 days after the season's first day only
  // when +0x1789480 is 31 ("Never"); CallerA is not ported (settings audit S131-2 residual).
  if (w.transfer_stops == 31)
    rep.issues.push_back("scout day: stops setting 31 (Never): ScoutComponent_CallerA's event-0x31 step is not ported");
  rep.gated = true;
  ScoutBlock& b = *w.scout;
  if (stop_status_2)
    for (auto& rec : b.records)
      for (auto& s : rec.slots) s.flag = 0;
  scout_upkeep(w, b, {});  // shortcut: no user-club negotiations (scout_upkeep's header)
  if (w.date == w.season_start) return rep;
  scout_update_ratings(w, t, b);
  size_t active = 0;
  for (const auto& rec : b.records) active += uint8_t(rec.w1c) != 0;
  const uint32_t bar = active ? 30 / uint32_t(active) : 0;
  const ml::Team* user = w.user_team();
  for (size_t i = 0; i < 3; ++i) {
    const ScoutRecord& rec = b.records[i];
    if (uint8_t(rec.w1c) == 0) continue;
    const uint32_t draw = rng.below(1000);
    ++rep.draws;
    uint8_t mode = 0;
    if (draw < bar && !ref_valid(rec.ref)) mode = 1;
    else if (rec.last_day == ml::kDateInvalid || ml::days_between(w.date, rec.last_day) <= 13) continue;
    if (!user) {
      rep.issues.push_back("scout day: a step is due but the World has no user club; skipped");
      continue;
    }
    const ClubPlan plan = build_club_plan(w, t, size_t(user - w.teams.data()));  // FUN_140EE1920's copy, rebuilt per step
    ScoutStepInput in;
    in.tables = &t;
    in.scout = &t.scout;
    in.plan = &plan;
    in.mode = mode;
    const ScoutStepReport r = scout_step(w, b, i, in, rng);
    ++rep.steps;
    rep.issues.insert(rep.issues.end(), r.issues.begin(), r.issues.end());
    if (r.wake_date != ml::kDateInvalid) w.user_wake_date = r.wake_date;
  }
  if (!b.found.empty()) w.user_wake_date = scout_list_next_day(w.date);  // FUN_140F1B8A0
  return rep;
}

}  // namespace pes::scout
