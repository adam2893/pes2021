// A career as a person plays it, whatever shows it: a terminal, menus or a test. The order of things at a stop is here, once for every host:
// the step, the deadline day's hours, the scenes, the news and the mails, then the manager's commands (the original's flow files: CmnInfoAccumulation,
// CmnReportEventCheck, CmnInfoAccumulationAfterEvent). No screen, file or clock is known here.
#pragma once
#include <cstdint>
#include <functional>
#include <optional>

#include "competition/league_order.h"
#include "competition/xorshift_alt.h"
#include "ml/ml_day.h"
#include "ml/season_run.h"

namespace pes::ml {

struct Career {
  World world;
  // Both belong to the running program, not to the career: a career loaded in it goes on with them (keep_process_state, ml/world_save.h).
  pes::competition::Xorshift128 rng;
  pes::competition::XorshiftAlt alt;
  // Who plays his matches (MlOptions::play_match). Empty: the day step simulates them.
  std::function<pes::match::Report(const pes::match::Setup&)> play_match;
  // The stop's news and mails are still to come: they are written once its last scene is closed (career_scene).
  struct Reports { std::vector<World::Message> known; uint32_t last_stop; bool simulated; };
  std::optional<Reports> reports;
  size_t new_mails = 0;   // the mails of this stop
};

// The options of a played career: career_options, his own matches played by Career::play_match.
MlOptions played_options(Career& c);

// On to the next stop, at the latest to `until`. Nothing happens while a scene waits (RunReport::waiting_scene) or a dismissed manager has to choose
// a club (must_choose_club). A match of his that fails or whose report is refused comes out as an exception, and the career stands as before the call. At the new stop a deadline day's hours begin and its first scene is judged: waiting_scene is that of the new stop.
RunReport career_next(Career& c, const MlTables& t, uint32_t until, const RunObserver& observe = {});

// A new career stands at its first day: its first news and mails are to come. Once, before anything else is done with it.
void career_begins(Career& c, const MlTables& t);

// The scene that waits at this stop, -1 for none. Scenes are judged once per date, so asking again changes nothing; with the first -1 the stop's news and
// mails are written.
int career_scene(Career& c, const MlTables& t);

// A command of the manager (its dispatcher id) has run. On the deadline day it takes its hours, and as long as some are left the clubs work through
// the day once more. Returns the hours left; nothing on any other day. At 0 the day is over: the host goes on with career_next at once, as the game does.
std::optional<uint32_t> career_command_ran(Career& c, const MlTables& t, int command, DayReport* pass = nullptr);

}  // namespace pes::ml
