#include "ml/career.h"

#include <utility>

#include "ml/date.h"
#include "ml/deadline_day.h"
#include "ml/mailbox.h"
#include "ml/news.h"
#include "ml/played_match.h"
#include "ml/scenes.h"

namespace pes::ml {

MlOptions played_options(Career& c) {
  MlOptions o = career_options(c.world);
  o.sim_user_matches = true;
  o.play_match = c.play_match;
  o.alt_random = &c.alt;
  o.person_plays = true;
  return o;
}

RunReport career_next(Career& c, const MlTables& t, uint32_t until, const RunObserver& observe) {
  RunReport r;
  if ((r.waiting_scene = career_scene(c, t)) >= 0) return r;
  std::optional<Career> before;
  if (c.play_match && match_of_today(c.world)) before = c;
  const std::vector<World::Message> known = c.world.messages;
  const uint32_t from = first_stop_is_later(c.world) ? kDateInvalid : c.world.date;
  try {
    // MLScene_ProceedStatus 0x1412F42D0: a day of status 1 is worked through and the career goes on ("userskip"); one of status 2 opens the menu.
    do {
      const RunReport day = run_until(c.world, t, c.rng, until, played_options(c), observe, 1);
      r.must_choose_club = day.must_choose_club;
      if (day.steps == 0) break;
      r.steps += day.steps;
      r.switches += day.switches;
      r.preseason_deals += day.preseason_deals;
    } while (!stops_for_manager(c.world, c.world.date));
  } catch (...) {
    if (before) c = std::move(*before);
    throw;
  }
  if (r.steps == 0) return r;
  begin_deadline_day(c.world);
  c.reports = Career::Reports{known, from, !c.play_match};
  c.new_mails = 0;
  r.waiting_scene = career_scene(c, t);
  return r;
}

void career_begins(Career& c, const MlTables& t) {
  if (first_stop_is_later(c.world)) return;
  c.reports = Career::Reports{{}, kDateInvalid, false};
  career_scene(c, t);
}

int career_scene(Career& c, const MlTables& t) {
  SceneReport unused;
  const int id = next_scene(c.world, t, unused);
  if (id >= 0 || !c.reports) return id;
  const Career::Reports r = *std::exchange(c.reports, std::nullopt);
  write_news(c.world, t, r.last_stop, r.simulated);
  c.new_mails = send_mails(c.world, t, r.known, r.last_stop);
  return id;
}

std::optional<uint32_t> career_command_ran(Career& c, const MlTables& t, int command, DayReport* pass) {
  const uint32_t before = c.world.deadline_hours;
  if (before == 0) return std::nullopt;
  const uint32_t left = spend_deadline_hours(c.world, command);
  if (left != 0 && left != before) {
    const std::vector<World::Message> known = c.world.messages;
    run_deadline_pass(c.world, t, c.rng, pass, played_options(c));
    write_news(c.world, t, c.world.date);
    send_mails(c.world, t, known, c.world.date);
  }
  return left;
}

}  // namespace pes::ml
