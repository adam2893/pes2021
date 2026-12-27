#include "ml/career.h"

#include "ml/deadline_day.h"
#include "ml/played_match.h"
#include "ml/scenes.h"

namespace pes::ml {

MlOptions played_options(Career& c) {
  MlOptions o = career_options(c.world);
  o.sim_user_matches = true;
  o.play_match = c.play_match;
  o.alt_random = &c.alt;
  return o;
}

RunReport career_next(Career& c, const MlTables& t, uint32_t until, const RunObserver& observe) {
  std::optional<Career> before;
  if (c.play_match && match_of_today(c.world)) before = c;
  RunReport r;
  try {
    r = run_until(c.world, t, c.rng, until, played_options(c), observe, 1);
  } catch (...) {
    if (before) c = std::move(*before);
    throw;
  }
  if (r.steps == 0) return r;
  begin_deadline_day(c.world);
  r.waiting_scene = next_scene(c.world, t, r.scenes);
  return r;
}

int career_scene(Career& c, const MlTables& t) {
  SceneReport unused;
  return next_scene(c.world, t, unused);
}

std::optional<uint32_t> career_command_ran(Career& c, const MlTables& t, int command, DayReport* pass) {
  const uint32_t before = c.world.deadline_hours;
  if (before == 0) return std::nullopt;
  const uint32_t left = spend_deadline_hours(c.world, command);
  if (left != 0 && left != before) run_deadline_pass(c.world, t, c.rng, pass, played_options(c));
  return left;
}

}  // namespace pes::ml
