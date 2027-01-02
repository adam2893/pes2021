#include "ml/competition_day.h"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "ml/calendar.h"
#include "ml/club_rank_day.h"
#include "ml/competition_mode.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/played_match.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "ml/season_creation.h"
#include "ml/season_detail.h"
#include "team/condition.h"

namespace pes::ml {
namespace {

using Xorshift128 = pes::competition::Xorshift128;

constexpr int kSeasonBegins = 1, kLeagueEnds = 25, kWinterBegins = 27, kRankingDay = 32;   // types of calendar events

bool a_persons(const World& w, const Match& m) {
  const Team *h = w.team_of(m.home), *a = w.team_of(m.away);
  return h && a && (h->user || a->user);
}

// The next date with a status; 0 when a year holds none.
int64_t next_day(const World& w, const CompetitionTables& t, int64_t today) {
  if (w.august_start && !is_invalid_date(w.season_start) && today < day_number(w.season_start)) return day_number(w.season_start);
  for (int64_t n = today + 1; n <= today + 366; ++n)
    if (competition_day_status(w, t, date_from_day_number(n)) != 0) return n;
  return 0;
}

// What the matches decide, in the career's order (ml_day.cpp); each finds nothing to do where its competitions are not there. Not here: the club world
// cup's summer events and the friendlies, which the game leaves out of these modes too.
void competitions_go_on(detail::DayCtx& ctx) {
  const World& w = ctx.w;
  detail::day_results(ctx);
  detail::day_knockout_draws(ctx);
  if (w.mode.people.size() <= 1) detail::day_playoffs(ctx);   // promotion and the like
  detail::day_group_stages(ctx);
  detail::day_knockouts(ctx);
  if (w.mode.kind == World::Mode::Kind::league && !own_rules(w.mode)) detail::day_next_continental(ctx);
  detail::day_brackets(ctx);
  if (w.mode.kind == World::Mode::Kind::league && !own_rules(w.mode)) detail::day_season_end_draw(ctx);
}

// The season events of the day the step has reached.
void seasons_begin(World& w, const MlTables& t, Xorshift128& rng, DayReport& R) {
  if (own_rules(w.mode) || w.mode.kind == World::Mode::Kind::cup) {
    if (season_event_day(t.competitions, w.date)) R.records_filed += build_own_fixtures(w, t, mode_event_keys(w, t.competitions), rng);
    return;
  }
  const auto strengths = season_team_keys(w, t.development);
  std::optional<SeasonBuildReport> built;
  if (date_month(w.date) == 7 && date_day(w.date) == 1) built = run_season_build(w, t, rng, &strengths);
  if (w.day == 0 && !t.competitions.year_turn_regs.empty()) {
    std::vector<int> continental;   // as in the career: what is over of the calendar-year cups goes before the year's leagues are built
    for (int r : t.competitions.year_turn_regs) if ((r & 0x3FF) == 8 || (r & 0x3FF) == 9 || (r & 0x3FF) == 15) continental.push_back(r);
    detail::drop_regs(w, continental, w.year);
    built = run_year_build(w, t, w.year, rng, &strengths);
  }
  if (!built) return;
  // ResetRegulation: a knockout that is not drawn yet has no teams (captures of careers: regulation 4 in autumn, 16 in January).
  constexpr int kKnockout = 3;
  for (const auto& [id, r] : w.reg_words)
    if (r.type == kKnockout && r.may_enter() && std::none_of(w.matches.begin(), w.matches.end(), [id = id](const Match& m) { return m.reg == id; }))
      season_detail::set_counts(w, id, 0, 0);
  R.records_filed += built->records_filed;
  if (built->undated) R.unsupported.push_back("season build: " + std::to_string(built->undated) + " matches in rounds the game's calendar does not have");
}

}  // namespace

bool competitions_complete(const World& w) {
  return std::all_of(w.reg_words.begin(), w.reg_words.end(), [&](const auto& r) { return !r.second.may_enter() || regulation_complete(w, r.first); });
}

bool cup_over(const World& w) { return w.mode.kind == World::Mode::Kind::cup && competitions_complete(w); }

bool person_plays_on(const World& w, int reg, uint32_t day) {
  return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == reg && m.date == day && !m.played && a_persons(w, m); });
}

int competition_day_status(const World& w, const CompetitionTables& t, uint32_t date) {
  if (date == w.date && cup_over(w)) return 2;
  int status = 0;
  for (const Match& m : w.matches)
    if (m.date == date) {
      status = 1;
      if (!m.played && a_persons(w, m)) return 2;
    }
  if (w.mode.kind == World::Mode::Kind::league) {
    for (const uint16_t event : calendar_day_events(w, date)) {
      switch (event) {
        case 23: case 28: case 29: case 30: case 47: status = 2; break;
        case kLeagueEnds: if (!(w.august_start && w.year == 2020)) status = 2; break;
        case kWinterBegins: if (!(w.year == 2020 && date_month(w.date) == 1)) status = 2; break;
        case kSeasonBegins: case kRankingDay: case 12: case 50: case 51: case 52: case 53: case 56: case 57: case 58: status = 1; break;
        default: break;
      }
      if (status == 2) break;
    }
  }
  if (status == 0 && season_event_day(t, date)) status = 1;
  return status == 2 && w.august_start ? 1 : status;
}

void run_competition_day(World& w, const MlTables& t, Xorshift128& rng, DayReport& R, const MlOptions& opt) {
  R = {};
  R.day_before = w.day;
  R.date_before = w.date;
  R.day_after = w.day;
  R.date_after = w.date;
  if (cup_over(w)) return;
  const bool league = w.mode.kind == World::Mode::Kind::league, before_season = w.august_start;
  if (league && calendar_has_event(w, kSeasonBegins, w.date)) calendar_refill(w, t.competitions, w.date);

  detail::DayCtx ctx{w, t, rng, opt, R};
  const auto his_match = [&](Match& m, const pes::match::Report& r) {
    apply_played_match(w, t, m, r, rng);
    detail::match_over(ctx, m);
    detail::rest_opponent(w, m);
  };
  std::optional<PlayedMatch> played;
  if (const Match* now = opt.play_match ? match_of_today(w) : nullptr) {
    Match& m = w.matches[size_t(now - w.matches.data())];
    PlayedMatch p = play_match_of_his(w, t, m, rng, opt, &R.unsupported);
    const bool last = std::none_of(w.matches.begin(), w.matches.end(), [&](const Match& x) { return &x != &m && x.date == w.date && !x.played && a_persons(w, x); });
    if (!last) { his_match(m, p.report); return; }   // the next one's menu comes first, the day ends with the last
    played = std::move(p);
  }
  for (Match* m : detail::todays_matches(w)) {
    if (m->played || m->date != w.date || !w.team_of(m->home) || !w.team_of(m->away)) continue;
    const bool his = a_persons(w, *m);
    if (his && played) continue;   // after the others, below
    detail::simulate_match(ctx, *m, his);
    if (his) detail::rest_opponent(w, *m);
    if (w.mode.fatigue) detail::tire_players(w, *m);
    detail::match_over(ctx, *m);
  }
  if (played)
    for (Match& m : w.matches)
      if (m.record == played->record && m.date == w.date && !m.played) { his_match(m, played->report); break; }
  competitions_go_on(ctx);

  const int64_t today = day_number(w.date), new_year = day_number(make_date(date_year(w.date) + 1, 1, 1));
  int64_t next = next_day(w, t.competitions, today);
  if (league && (next <= 0 || next >= new_year)) {
    calendar_refill(w, t.competitions, date_from_day_number(new_year));
    next = next_day(w, t.competitions, today);
  }
  if (next <= 0 || cup_over(w)) return;
  const uint32_t reached = date_from_day_number(next);
  const int days = int(next - today);
  R.days_passed = days;
  R.advanced = true;
  if (!before_season) {
    if (w.mode.injuries && w.date != w.season_start) detail::injuries_day(ctx, days, reached);
    if (w.mode.fatigue)
      for (size_t i = 0; i < w.players.size(); ++i)
        if (w.players[i].stamina < 100) w.players[i].stamina = pes::team::recover_stamina(w.players[i].stamina, w.dev[i].f[0x27], days);
    detail::condition_day(ctx, reached);
  }
  if (const Match* m = detail::match_of_his(w, reached)) {
    if (w.mode.fatigue && !before_season) detail::opponent_stamina(w, *m, reached);
    detail::prepare_match(ctx, *m, reached);
  }
  set_date(w, reached);
  if (w.august_start && !date_before(w.date, w.season_start)) w.august_start = false;
  seasons_begin(w, t, rng, R);
  if (league && calendar_has_event(w, kRankingDay, w.date)) rebuild_club_ranking(w);
  w.duty_from = w.date;
  R.day_after = w.day;
  R.date_after = w.date;
}

RunReport competition_next(Career& c, const MlTables& t, uint32_t until, const RunObserver& observe) {
  RunReport r;
  std::optional<Career> before;
  if (c.play_match && match_of_today(c.world)) before = c;
  MlOptions o;
  o.sim_user_matches = true;
  o.play_match = c.play_match;
  o.person_plays = true;
  try {
    do {
      if (!date_before(c.world.date, until)) break;
      DayReport day;
      const uint32_t from = c.world.date;
      run_competition_day(c.world, t, c.rng, day, o);
      if (!day.advanced && day.matches_played == 0) break;
      ++r.steps;
      if (observe) {
        RunEvent e{RunStage::AfterDay, from, c.world.date};
        e.day = &day;
        observe(e, std::as_const(c.world), std::as_const(c.rng));
      }
      if (!day.advanced) break;
    } while (competition_day_status(c.world, t.competitions, c.world.date) != 2);
  } catch (...) {
    if (before) c = std::move(*before);
    throw;
  }
  // Of several people the one whose match comes next is the manager the pages speak of.
  if (const Match* m = match_of_today(c.world)) {
    const Team* home = c.world.team_of(m->home);
    c.world.manager_club = home && home->user ? m->home : m->away;
  }
  return r;
}

}  // namespace pes::ml
