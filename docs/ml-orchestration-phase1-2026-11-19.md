# Master League season orchestration, phase 1: findings and proposal (2026-11-19)

> Note (2026-11-19, correction C2): the switch is now split around the build, and the stages are SeasonEnd, BeforeBuild, AfterBuild, SwitchDone,
> SeasonStart (`src/game/ml/season_run.h`). The stage names below are the Phase 1 design as written.
>
> Note (2026-11-20, engineering audit step 8): `ml_day.cpp` line numbers below refer to the file at commit 9ea0559, before it was split;
> see "Where the code is now" in `docs/engineering-audit-2026-11-18.md`.

Step 7 of the engineering audit (`docs/engineering-audit-2026-11-18.md`). Phase 1 only: investigation and design. No code has changed.
Track C. Regression baselines: `private-reference/remediation/audit5_fix3b.tsv` (metrics) and `state5_fix3b.tsv` (world and generator
hashes), both from commit a768166.

## 1. What owns what today

| Lifecycle part | Owner today | Evidence |
|---|---|---|
| Daily step: matches, systems, date advance to the next stop | `run_day` (src/game/ml/ml_day.cpp) | code |
| 1 January: ageing, winter leavers, winter renewals | inside `run_day` (Block::WinterSwitch, `run_winter_switch`) | ml_day.cpp:1801 |
| 2 to 31 January transfer window, one call per passed day | inside `run_day` (Block::WinterWindow) | ml_day.cpp:2056 |
| 1 September / 1 February contract expiry | inside `run_day` | ml_day.cpp:2066 |
| Stopping at 1 July | the caller (`MlOptions::stop_date`) | audit, ml_season |
| 1 July season switch (`run_season_switch`) | the caller | audit, ml_season, ml_consistency |
| 1 July season build (`run_season_build`, with `season_team_keys` taken before the switch) | the caller | same |
| Summer window, 1 July to 31 August (`run_preseason_day`, day index 181 to 242) | the caller | audit only |

The winter half of the year is production code; the summer half exists only in test harnesses. That asymmetry is the gap.

## 2. The harness sequences compared

**ml_audit_test (the reference; five seasons from probe 38 dump 1, 16 March 2021, to 1 October 2025, 936 steps).** Per loop iteration:
1. If the date is 1 July and this year has not switched: observe (season end), `keys = season_team_keys(w)`, `run_season_switch`, observe
   (after switch; includes `season_lists` on a copy of the generator), `run_season_build(keys)`, observe (`S<y>.build` snapshot),
   `run_preseason_day(181)`.
2. Stop date: `next_stop_day`, clamped to the next 1 July; after the last switch, clamped to 1 October and the run ends there.
3. Before the step: if the step will cross 31 December, observe (calendar-year families).
4. `run_day`. Stall guard: abort after more than 5 steps that do not advance the date.
5. For every window day the step passed (day index 182 to 242, only in a year this run switched): `run_preseason_day(i)`.
6. Observe: checkpoints on the step that crosses 1 October, 20 December and 5 February (`S<y>.oct`, `S<y>.feb` snapshots).

Test-only state changes, outside the loop: user flags cleared (CPU policy, unless `PES_AUDIT_USER=idle`), `sim_user_matches = true`,
fixed seed or `PES_AUDIT_SEED`. Everything inside the loop besides steps 1, 2, 4 and 5 is observation (metrics, World copies,
generator copies).

**ml_season_test.** Season 1: `run_day` from probe 38 to the probe 40 end dump (within one season). Season 2: from a separate
dump to 28 June 2022, then `run_day` with `stop_date` 1 July, switch and build, then `run_day` to 30 September. **No
`run_preseason_day` calls.** Its generator path after 1 July 2022 therefore differs from the audit's sequence by design.

**ml_consistency_test.** Replays single game step pairs. On the three switch pairs it copies game state into the model before the
switch (user squad, wages, popularity bits), injects the finance draws, uses keys from the game's after-dump (`build_time_keys`) and
resynchronises the generator from logs. Pure replay: stays as it is.

**ml_day_replay_test, ml_deals_test, transfer_model_test, club_money_test.** Call the switch or preseason days in isolation, on dumps,
as smoke or replay checks. Stay as they are.

**transfer_behaviour_test, ml_finance_test, ml_continental*_test, ml_libafc_test.** `run_day` loops that do not cross 1 July
(transfer_behaviour stops at 3 January 2023). Not affected.

**pes_host `--ml-days <dump> <n>` (src/platform/ml_cli.cpp).** Runs `run_day` n times with the default options and prints each
step. It never stops at 1 July, never switches, never builds and never runs the summer window. Past 1 July the world keeps
stepping with no new season.

## 3. The 1 July lifecycle

- Model, as the audit runs it: the step that arrives at 1 July, then switch, build, preseason day 181; the next `run_day` call
  plays 1 July's own matches and moves on.
- Game (probe 48, the 30 June to 1 July step, draw log; FINDINGS 2026-11-14 and the ml_consistency comments): CPU daily work
  (renewals, transfer search), the two finance `Below(21)`, the build (draws from 148,665), then the season development (from
  161,406). The model's `run_season_switch` develops players before the build. That is an existing model order inside the switch,
  approximate, and out of scope here; the driver keeps it.
- Calendar events after the dump's year are not in the model's day table (ml_season_test comment), so `next_stop_day` alone does not
  stop at 1 July in later seasons. The clamp to 1 July is required, not a convenience.

## 4. Calendar indices and leap years

The engine uses 365-day years (`kMonthStart`, ml_day.cpp:43-55): 1 July is always day index 181, 31 August 242, 1 March 59.

- **Probable (FINDINGS 2026-11-17):** the game's calendar has no 29 February. Every inline date add found uses February = 28 (111
  loads in 86 functions, two in `ML_DayStep_Outer`); the day-index table maps a date to 0..364; the per-day record table has 365
  slots. Not confirmed: the routine that advances the day word was not found in plain code, and no dump (2020 to 2023) spans a
  29 February.
- Hard-coded indices, all consistent with that calendar: 180 / 181 (season boundary for table dates, ml_day.cpp:568, 607, 1040,
  1162, 1274, 1867); 181..242 (summer window, transfer_model.cpp:306 `day_index - 181`; audit `j + 61`); January days 2..31
  (winter window); months 9 and 2 (contract expiry); 1 October, 20 December, 5 February (audit checkpoints, test only).
- The audit already crosses February 2024 with no family failure. A leap-year transition test can only show that the model is
  self-consistent; whether the game skips 29 February stays **unverified** until a capture crosses one.
- FINDINGS line 1871 ("the leap-year date shift [is] not handled") predates the 2026-11-17 entry and is stale; to be marked
  superseded, not deleted.

## 5. Proposed interface (smallest that reproduces the audit)

New header `src/game/ml/season_run.h`, implementation `season_run.cpp`; no class hierarchy, no scheduler.

```cpp
namespace pes::ml {
enum class RunStage { SeasonEnd, AfterSwitch, AfterBuild, BeforeStep, AfterStep };
struct RunEvent {
  RunStage stage;
  int year = 0;                        // the season year of a switch, else the calendar year of the step
  uint32_t step_from = 0, step_to = 0; // BeforeStep: the step's start and planned stop; AfterStep: start and reached date
  const DayReport* day = nullptr;      // AfterStep
  const SwitchReport* sw = nullptr;    // AfterSwitch, AfterBuild
  const SeasonBuildReport* build = nullptr;  // AfterBuild
  size_t preseason_deals = 0;          // AfterStep: summer-window deals made after this step (AfterBuild: 0, day 181 runs next)
};
// Observational only: receives const state; it cannot change the world or draw from the generator. It may throw to abort the run.
using RunObserver = std::function<void(const RunEvent&, const World&, const pes::competition::Xorshift128&)>;
struct RunReport { size_t steps = 0, switches = 0, preseason_deals = 0; };
// Advances the world to `until` (a date word): day steps, the 1 July switch and build when a step reaches 1 July, the summer window
// days. Throws if a step does not advance the date.
RunReport run_until(World& w, const MlTables& t, pes::competition::Xorshift128& rng, uint32_t until, const MlOptions& opt = {},
                    const RunObserver& observe = {}, size_t max_steps = SIZE_MAX);
}
```

Behaviour, each line taken from the audit's loop:
- the stop date of every step is clamped to the next 1 July and to `until`;
- on arriving at 1 July: SeasonEnd, `season_team_keys`, `run_season_switch`, AfterSwitch, `run_season_build`, AfterBuild,
  `run_preseason_day(181)`;
- after each `run_day`, `run_preseason_day` for each passed day 182..242;
- `max_steps` lets the host keep its "n steps" argument.

Two intentional differences from the audit loop, neither exercised by any reference run (all start in March):
1. **Start on 1 July.** The audit would switch a world loaded on 1 July; the driver will not, because a game dump dated 1 July was
   saved after the game's 1 July step, which holds the switch (probable, probe 42 day 180 to 181). The driver switches only when a step
   arrives at 1 July.
2. **Start inside the summer window.** The audit runs window days only in a year it switched itself; the driver runs them for every
   window day a step passes, since a game dump in July or August is already past its switch. Without this the host would skip the
   window for a mid-window dump.

Kept outside the driver (test-only): user-flag policy, seed choice, `sim_user_matches`, every metric and copy, the replay hooks
already in `MlOptions` (`on_block`, `present`, `forced_group_order`, `world_cup_state`), injected finance draws, and game-derived
build keys. The driver passes `MlOptions` through unchanged and calls `run_season_switch` with no finance draws.

## 6. Migration plan (one commit each, stop on any unexpected difference)

1. `season_run.h/.cpp` and `ml_orchestration_test`: from probe 38 dump 1, the audit's sequence (a copy of its loop with the metrics
   stripped) and `run_until` side by side for three seasons, with an observer that records `world_state::snapshot` and the generator
   state at every stage; assert equality at every SeasonEnd, AfterSwitch, AfterBuild and AfterStep. Plus a start-on-1-July case and a
   mid-window case for the two intentional differences.
2. `pes_host --ml-days` on `run_until` (`until` = far future, `max_steps` = n), printing from the AfterStep observer; a ctest smoke run
   with data that crosses 1 July and checks one switch and one build happened.
3. `ml_audit_test` on `run_until`, its checkpoints moved into the observer. Accept only if `audit5_*.tsv` and `state5_*.tsv` are
   byte-identical to `audit5_fix3b.tsv` and `state5_fix3b.tsv`.
4. Not migrated: ml_season_test (its season 3 has no summer window; migrating would change its generator path, so it would need its
   own reviewed baseline; proposed to leave it), ml_consistency_test, ml_day_replay_test, ml_deals_test, transfer and money tests.

## 7. Verification strategy

After each commit: full ctest with data (60 + the new test); five-season seed-0 audit against `audit5_fix3b.tsv` and
`state5_fix3b.tsv` (every component, every stage, generator state); ml_consistency full output diffed against the pre-change run;
ctest without data, checking the skip codes (77 for game-dependent parts). Leap year: a run through 28 February to 1 March 2024 that
checks the day sequence and the absence of a 29 February step; reported as model self-consistency, game behaviour unverified.

## 8. Risks

- Observer placement: a stage boundary one call off changes no state but moves a snapshot; the equivalence test catches it.
- The audit's stall guard tolerates 5 non-advancing steps; the driver throws on the first. `run_day` always advances (next stop or
  one day), so no reference run is affected; noted as a difference in failure handling only.
- Exceptions from the observer leave the world mid-run, as the audit's abort does today.
- Run time: the equivalence test runs the sequence twice; three seasons keeps it near the audit's own time.

## 9. Unresolved original-game semantics

1. Order inside the game's 1 July step (renewals, finance, build, development) against the model's switch (development before
   the build): known difference, unchanged.
2. Whether a game dump dated 1 July is always post-switch: probable from probe 42; the driver relies on it.
3. 29 February: probable absent; the day-advance routine is not read.
4. The 1 January order of loan returns, leavers and renewals (FINDINGS 2026-11-19): unresolved, inside `run_day`, untouched.
5. `next_stop_day`'s ignore set and the missing calendar events after the dump's year: probable rule; the 1 July clamp papers over
   the second.
