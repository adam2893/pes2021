// Production season driver (engineering audit 2026-11-18, step 7; design docs/ml-orchestration-phase1-2026-11-19.md). It owns the parts of
// the Master League year that run_day leaves to its caller: stopping at 1 July, the season switch and build there, and the summer transfer
// window (1 July to 31 August, day index 181 to 242). The sequence was the one ml_audit_test ran before it moved here; since correction C2
// (2026-11-19) the switch is split around the build in the game's order. Nothing in it is a new algorithm.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>

#include "ml/ml_day.h"
#include "ml/season_build.h"

namespace pes::ml {

enum class RunStage {
  BeforeStep,   // before a run_day call
  AfterDay,     // right after run_day, before the summer window days the step passed
  AfterStep,    // after those window days
  SeasonEnd,    // a step has reached 1 July; before the switch
  BeforeBuild,  // after run_season_switch_pre (loan returns, renewals, switch-day deals), before the build
  AfterBuild,   // after run_season_build, before run_season_switch_post
  SwitchDone,   // after run_season_switch_post (retirement, development, regens, finance), before the 1 July window day
  SeasonStart,  // after the 1 July window day (day index 181): the new season's first state
};
const char* run_stage_name(RunStage s);

struct RunEvent {
  RunStage stage = RunStage::BeforeStep;
  uint32_t step_from = 0;                     // BeforeStep, AfterDay, AfterStep: the date the step starts from
  uint32_t step_to = 0;                       // BeforeStep: the stop date the driver passes to run_day (0 = run_day's own next stop);
                                              // AfterDay, AfterStep: the date reached
  const DayReport* day = nullptr;             // AfterDay, AfterStep
  const std::map<uint32_t, int>* keys = nullptr;  // BeforeBuild: the build's cup sort keys (taken after the pre-build part)
  const SwitchReport* sw = nullptr;           // BeforeBuild, AfterBuild (pre-build part only), SwitchDone (complete)
  const SeasonBuildReport* build = nullptr;   // AfterBuild, SwitchDone
  size_t preseason_deals = 0;                 // AfterStep: deals of the window days after the step; SeasonStart: deals of 1 July
};

// Observers watch; they do not take part. They receive const state, must not change the world or draw from the generator (no const_cast,
// no copy written back), and the pointers in RunEvent are valid only during the call. An exception from an observer ends the run at once:
// it propagates out of run_until, the step is not retried and the world is left as it was at that stage.
using RunObserver = std::function<void(const RunEvent&, const World&, const pes::competition::Xorshift128&)>;

struct RunReport {
  size_t steps = 0;            // run_day calls
  size_t switches = 0;         // season switches (each with its build and its 1 July window day)
  size_t preseason_deals = 0;  // all summer window deals, 1 July included
  bool must_choose_club = false;  // the run stopped because the dismissed manager has to choose a club (ml/manager_posts.h) and has none
  int waiting_scene = -1;      // without MlOptions::scene_answer: the story scene the run stopped at; close it (ml/scenes.h) and run on
  SceneReport scenes;          // without MlOptions::scene_answer: the scenes of the stops the run came to
  size_t mails = 0;            // career_next (ml/career.h): the mails the new stop has brought, the last ones of World::mailbox
};

// Advances the world until its date reaches `until` (a date word), `max_steps` run_day calls have run or a story scene waits for the manager,
// whichever comes first.
//  - Every step's stop is run_day's own next stop (next_stop_day), cut to the next 1 July and to `until`; opt.stop_date is ignored and
//    the other options pass through to run_day unchanged.
//  - A step that reaches 1 July is followed, before anything else, by run_season_switch_pre, season_team_keys, run_season_build,
//    run_season_switch_post and the 1 July window day (the game's order, FINDINGS 2026-11-19), also when that step is the last one allowed or 1 July is `until`. A world dated 1 July is therefore always past its
//    switch, as a game dump of that date is (probable, probe 42), and a run that starts on 1 July does not switch again.
//  - After each step, run_preseason_day for each window day 182..242 the step passed, whether or not this run made that season's switch;
//    while the first window is closed (ml::first_window_open) only the club pass of the day the step stops on.
//    Each of these days ends with the manager's offers and the coaches' due moves (manager_offers_day, coach_moves_day).
//  - Throws std::runtime_error when a step does not advance the date.
// Switches, builds and window days do not count against max_steps.
RunReport run_until(World& w, const MlTables& t, pes::competition::Xorshift128& rng, uint32_t until, const MlOptions& opt = {},
                    const RunObserver& observe = {}, size_t max_steps = SIZE_MAX);

}  // namespace pes::ml
